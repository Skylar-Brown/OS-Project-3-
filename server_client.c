#include "server.h"

#define DEFAULT_ROOM "Lobby"

// USE THESE LOCKS AND COUNTER TO SYNCHRONIZE
extern int numReaders;
extern pthread_mutex_t rw_lock;
extern pthread_mutex_t mutex;

extern struct node *head;
extern const char *server_MOTD;

/*************** Reader/Writer helpers ****************/

static void reader_lock(void) {
    pthread_mutex_lock(&mutex);
    numReaders++;
    if (numReaders == 1) {
        pthread_mutex_lock(&rw_lock);
    }
    pthread_mutex_unlock(&mutex);
}

static void reader_unlock(void) {
    pthread_mutex_lock(&mutex);
    numReaders--;
    if (numReaders == 0) {
        pthread_mutex_unlock(&rw_lock);
    }
    pthread_mutex_unlock(&mutex);
}

static void writer_lock(void) {
    pthread_mutex_lock(&rw_lock);
}

static void writer_unlock(void) {
    pthread_mutex_unlock(&rw_lock);
}

/*************** Utility helpers ****************/

static char *trimwhitespace(char *str) {
    char *end;

    while (isspace((unsigned char)*str)) str++;

    if (*str == 0)  // All spaces?
        return str;

    end = str + strlen(str) - 1;
    while (end > str && isspace((unsigned char)*end)) end--;
    end[1] = '\0';

    return str;
}

static bool share_any_room(struct node *a, struct node *b) {
    for (int i = 0; i < a->room_count; i++) {
        if (user_in_room(b, a->rooms[i])) {
            return true;
        }
    }
    return false;
}

/*
 * Main thread for each client.
 * Receives all messages and commands from this client.
 */
void *client_receive(void *ptr) {
    int client = *(int *)ptr;  // socket
    free(ptr);

    int received, i;
    char buffer[MAXBUFF], sbuffer[MAXBUFF];  
    char tmpbuf[MAXBUFF];  
    char cmd[MAXBUFF];
    char username[20];
    char *arguments[80];

    // Send MOTD
    send(client, server_MOTD, strlen(server_MOTD), 0);

    // Create guest username
    snprintf(username, sizeof(username), "guest%d", client);

    // Add user to global list and to Lobby
    writer_lock();
    head = insertFirstU(head, client, username);
    struct node *u = findUBySocket(head, client);
    if (u) {
        add_room_to_user(u, DEFAULT_ROOM);
    }
    writer_unlock();

    while (1) {
        if ((received = read(client, buffer, MAXBUFF - 1)) <= 0) {
            // client disconnected
            writer_lock();
            struct node *disc = findUBySocket(head, client);
            if (disc) {
                remove_user_from_all_dms(head, disc->username);
                head = removeUserBySocket(head, client);
            }
            writer_unlock();
            close(client);
            return NULL;
        }

        buffer[received] = '\0';
        strcpy(cmd, buffer);  
        strcpy(sbuffer, buffer);

        // Tokenize
        arguments[0] = strtok(cmd, delimiters);
        i = 0;
        while (arguments[i] != NULL && i < 79) {
            arguments[i] = trimwhitespace(arguments[i]);
            arguments[++i] = strtok(NULL, delimiters);
        }

        if (arguments[0] == NULL) {
            snprintf(buffer, sizeof(buffer), "chat>");
            send(client, buffer, strlen(buffer), 0);
            continue;
        }

        // Make a local copy of sender node pointer
        reader_lock();
        struct node *sender = findUBySocket(head, client);
        reader_unlock();

        if (!sender) {
            // Something went wrong; drop connection.
            close(client);
            return NULL;
        }

        /******************* COMMANDS *******************/

        if (strcmp(arguments[0], "create") == 0 && arguments[1]) {
            printf("create room: %s\n", arguments[1]);

            writer_lock();
            add_room_to_user(sender, arguments[1]);  // auto-join creator
            writer_unlock();

            snprintf(buffer, sizeof(buffer), "Room '%s' created/joined.\nchat>", arguments[1]);
            send(client, buffer, strlen(buffer), 0);
        }
        else if (strcmp(arguments[0], "join") == 0 && arguments[1]) {
            printf("join room: %s\n", arguments[1]);

            writer_lock();
            add_room_to_user(sender, arguments[1]);
            writer_unlock();

            snprintf(buffer, sizeof(buffer), "Joined room '%s'.\nchat>", arguments[1]);
            send(client, buffer, strlen(buffer), 0);
        }
        else if (strcmp(arguments[0], "leave") == 0 && arguments[1]) {
            printf("leave room: %s\n", arguments[1]);

            writer_lock();
            bool ok = remove_room_from_user(sender, arguments[1]);
            writer_unlock();

            if (ok) {
                snprintf(buffer, sizeof(buffer), "Left room '%s'.\nchat>", arguments[1]);
            } else {
                snprintf(buffer, sizeof(buffer), "Not in room '%s'.\nchat>", arguments[1]);
            }
            send(client, buffer, strlen(buffer), 0);
        } 
        else if (strcmp(arguments[0], "connect") == 0 && arguments[1]) {
            printf("connect to user: %s \n", arguments[1]);

            writer_lock();
            struct node *target = findU(head, arguments[1]);
            if (!target) {
                snprintf(buffer, sizeof(buffer), "User '%s' not found.\nchat>", arguments[1]);
            } else if (target == sender) {
                snprintf(buffer, sizeof(buffer), "Cannot DM yourself.\nchat>");
            } else {
                add_dm_connection(sender, target);
                snprintf(buffer, sizeof(buffer), "DM connection to '%s' established.\nchat>", arguments[1]);
            }
            writer_unlock();

            send(client, buffer, strlen(buffer), 0);
        }
        else if (strcmp(arguments[0], "disconnect") == 0 && arguments[1]) {
            printf("disconnect from user: %s\n", arguments[1]);

            writer_lock();
            struct node *target = findU(head, arguments[1]);
            if (!target) {
                snprintf(buffer, sizeof(buffer), "User '%s' not found.\nchat>", arguments[1]);
            } else {
                remove_dm_connection(sender, target);
                snprintf(buffer, sizeof(buffer), "DM connection to '%s' removed.\nchat>", arguments[1]);
            }
            writer_unlock();

            send(client, buffer, strlen(buffer), 0);
        }                  
        else if (strcmp(arguments[0], "rooms") == 0) {
            printf("List all the rooms\n");

            reader_lock();
            char rooms_buf[MAXBUFF];
            list_all_rooms(head, rooms_buf, sizeof(rooms_buf));
            reader_unlock();

            buffer[0] = '\0';
            strncat(buffer, rooms_buf, sizeof(buffer) - 1);
            strncat(buffer, "chat>", sizeof(buffer) - strlen(buffer) - 1);
            send(client, buffer, strlen(buffer), 0);
        }   
        else if (strcmp(arguments[0], "users") == 0) {
            printf("List all the users\n");

            reader_lock();
            char users_buf[MAXBUFF];
            list_all_users(head, users_buf, sizeof(users_buf));
            reader_unlock();

            buffer[0] = '\0';
            strncat(buffer, users_buf, sizeof(buffer) - 1);
            strncat(buffer, "chat>", sizeof(buffer) - strlen(buffer) - 1);
            send(client, buffer, strlen(buffer), 0);
        }                           
        else if (strcmp(arguments[0], "login") == 0 && arguments[1]) {
            writer_lock();
            char oldname[MAX_NAME_LEN];
            strncpy(oldname, sender->username, MAX_NAME_LEN - 1);
            oldname[MAX_NAME_LEN - 1] = '\0';

            bool ok = rename_user(head, client, arguments[1]);
            if (ok) {
                // update other users' DM lists
                struct node *cur = head;
                while (cur != NULL) {
                    for (int j = 0; j < cur->dm_count; j++) {
                        if (strcmp(cur->dms[j], oldname) == 0) {
                            strncpy(cur->dms[j], arguments[1], MAX_NAME_LEN - 1);
                            cur->dms[j][MAX_NAME_LEN - 1] = '\0';
                        }
                    }
                    cur = cur->next;
                }
                snprintf(buffer, sizeof(buffer), "Logged in as '%s'.\nchat>", arguments[1]);
            } else {
                snprintf(buffer, sizeof(buffer), "Username '%s' is already in use.\nchat>", arguments[1]);
            }
            writer_unlock();

            send(client, buffer, strlen(buffer), 0);
        } 
        else if (strcmp(arguments[0], "help") == 0 ) {
            snprintf(buffer, sizeof(buffer),
                     "login <username>  - login with username\n"
                     "create <room>     - create a room\n"
                     "join <room>       - join a room\n"
                     "leave <room>      - leave a room\n"
                     "users             - list all users\n"
                     "rooms             - list all rooms\n"
                     "connect <user>    - connect to user (DM)\n"
                     "disconnect <user> - disconnect from user (DM)\n"
                     "exit / logout     - exit chat\n"
                     "help              - show this help\n"
                     "chat>");
            send(client, buffer, strlen(buffer), 0);
        }
        else if (strcmp(arguments[0], "exit") == 0 || strcmp(arguments[0], "logout") == 0) {
            writer_lock();
            struct node *disc = findUBySocket(head, client);
            if (disc) {
                remove_user_from_all_dms(head, disc->username);
                head = removeUserBySocket(head, client);
            }
            writer_unlock();
            close(client);
            return NULL;
        }                         
        else {
            /******************* CHAT MESSAGE *******************/
            // sbuffer contains original text including newline
            // Build tag "::username> message"
            char usertag[64];
            snprintf(usertag, sizeof(usertag), "::%s> ", sender->username);

            tmpbuf[0] = '\0';
            strncat(tmpbuf, "\n", sizeof(tmpbuf) - 1);
            strncat(tmpbuf, usertag, sizeof(tmpbuf) - strlen(tmpbuf) - 1);
            strncat(tmpbuf, sbuffer, sizeof(tmpbuf) - strlen(tmpbuf) - 1);
            strncat(tmpbuf, "chat>", sizeof(tmpbuf) - strlen(tmpbuf) - 1);

            // send to all users sharing a room or with DM connection
            reader_lock();
            struct node *currentUser = head;
            while (currentUser != NULL) {
                if (currentUser->socket != client) {
                    bool should_send = false;

                    if (share_any_room(sender, currentUser)) {
                        should_send = true;
                    }
                    if (is_dm_connected(sender, currentUser)) {
                        should_send = true;
                    }

                    if (should_send) {
                        send(currentUser->socket, tmpbuf, strlen(tmpbuf), 0);
                    }
                }
                currentUser = currentUser->next;
            }
            reader_unlock();

            // re-prompt sender
            snprintf(buffer, sizeof(buffer), "chat>");
            send(client, buffer, strlen(buffer), 0);
        }

        memset(buffer, 0, sizeof(buffer));
        memset(sbuffer, 0, sizeof(sbuffer));
        memset(tmpbuf, 0, sizeof(tmpbuf));
    }

    return NULL;
}
