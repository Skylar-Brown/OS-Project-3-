#include "list.h"

/*************** Basic user list ops ****************/

struct node* insertFirstU(struct node *head, int socket, const char *username) {
    if (findU(head, username) != NULL) {
        printf("Duplicate: %s\n", username);
        return head;
    }

    struct node *link = (struct node*) malloc(sizeof(struct node));
    if (!link) {
        perror("malloc");
        return head;
    }

    memset(link, 0, sizeof(*link));
    link->socket = socket;
    strncpy(link->username, username, MAX_NAME_LEN - 1);
    link->username[MAX_NAME_LEN - 1] = '\0';

    link->next = head;
    return link;
}

struct node* findU(struct node *head, const char* username) {
    struct node* current = head;
    if (!head) return NULL;

    while (current != NULL) {
        if (strcmp(current->username, username) == 0) {
            return current;
        }
        current = current->next;
    }
    return NULL;
}

struct node* findUBySocket(struct node *head, int socket) {
    struct node *current = head;
    while (current != NULL) {
        if (current->socket == socket) {
            return current;
        }
        current = current->next;
    }
    return NULL;
}

struct node* removeUserBySocket(struct node *head, int socket) {
    struct node *current = head;
    struct node *prev = NULL;

    while (current != NULL) {
        if (current->socket == socket) {
            if (prev == NULL) {
                head = current->next;
            } else {
                prev->next = current->next;
            }
            free(current);
            return head;
        }
        prev = current;
        current = current->next;
    }
    return head;
}

bool rename_user(struct node *head, int socket, const char *newname) {
    if (findU(head, newname) != NULL) return false; // already taken

    struct node *u = findUBySocket(head, socket);
    if (!u) return false;

    strncpy(u->username, newname, MAX_NAME_LEN - 1);
    u->username[MAX_NAME_LEN - 1] = '\0';
    return true;
}

void remove_user_from_all_dms(struct node *head, const char *username) {
    struct node *cur = head;
    while (cur != NULL) {
        for (int i = 0; i < cur->dm_count; ) {
            if (strcmp(cur->dms[i], username) == 0) {
                // shift left
                for (int j = i; j < cur->dm_count - 1; j++) {
                    strncpy(cur->dms[j], cur->dms[j+1], MAX_NAME_LEN);
                }
                cur->dm_count--;
            } else {
                i++;
            }
        }
        cur = cur->next;
    }
}

/*************** Room operations ****************/

bool add_room_to_user(struct node *u, const char *room) {
    if (!u || !room) return false;
    if (u->room_count >= MAX_ROOMS_PER_USER) return false;

    for (int i = 0; i < u->room_count; i++) {
        if (strcmp(u->rooms[i], room) == 0) {
            return true; // already in room
        }
    }

    strncpy(u->rooms[u->room_count], room, MAX_NAME_LEN - 1);
    u->rooms[u->room_count][MAX_NAME_LEN - 1] = '\0';
    u->room_count++;
    return true;
}

bool remove_room_from_user(struct node *u, const char *room) {
    if (!u || !room) return false;

    for (int i = 0; i < u->room_count; i++) {
        if (strcmp(u->rooms[i], room) == 0) {
            // shift left
            for (int j = i; j < u->room_count - 1; j++) {
                strncpy(u->rooms[j], u->rooms[j+1], MAX_NAME_LEN);
            }
            u->room_count--;
            return true;
        }
    }
    return false;
}

bool user_in_room(struct node *u, const char *room) {
    if (!u || !room) return false;
    for (int i = 0; i < u->room_count; i++) {
        if (strcmp(u->rooms[i], room) == 0) return true;
    }
    return false;
}

/*************** DM operations ****************/

bool add_dm_connection(struct node *a, struct node *b) {
    if (!a || !b) return false;
    if (a == b) return false;

    // ensure not already present
    for (int i = 0; i < a->dm_count; i++) {
        if (strcmp(a->dms[i], b->username) == 0) {
            return true;
        }
    }
    if (a->dm_count >= MAX_DMS_PER_USER) return false;

    strncpy(a->dms[a->dm_count], b->username, MAX_NAME_LEN - 1);
    a->dms[a->dm_count][MAX_NAME_LEN - 1] = '\0';
    a->dm_count++;

    // symmetric
    for (int i = 0; i < b->dm_count; i++) {
        if (strcmp(b->dms[i], a->username) == 0) {
            return true;
        }
    }
    if (b->dm_count >= MAX_DMS_PER_USER) return true;

    strncpy(b->dms[b->dm_count], a->username, MAX_NAME_LEN - 1);
    b->dms[b->dm_count][MAX_NAME_LEN - 1] = '\0';
    b->dm_count++;

    return true;
}

bool remove_dm_connection(struct node *a, struct node *b) {
    if (!a || !b) return false;

    // remove b from a
    for (int i = 0; i < a->dm_count; ) {
        if (strcmp(a->dms[i], b->username) == 0) {
            for (int j = i; j < a->dm_count - 1; j++) {
                strncpy(a->dms[j], a->dms[j+1], MAX_NAME_LEN);
            }
            a->dm_count--;
        } else {
            i++;
        }
    }

    // remove a from b
    for (int i = 0; i < b->dm_count; ) {
        if (strcmp(b->dms[i], a->username) == 0) {
            for (int j = i; j < b->dm_count - 1; j++) {
                strncpy(b->dms[j], b->dms[j+1], MAX_NAME_LEN);
            }
            b->dm_count--;
        } else {
            i++;
        }
    }

    return true;
}

bool is_dm_connected(struct node *a, struct node *b) {
    if (!a || !b) return false;
    for (int i = 0; i < a->dm_count; i++) {
        if (strcmp(a->dms[i], b->username) == 0) return true;
    }
    return false;
}

/*************** Listing functions ****************/

void list_all_users(struct node *head, char *buf, size_t bufsize) {
    buf[0] = '\0';
    struct node *cur = head;

    while (cur != NULL) {
        char line[128];
        snprintf(line, sizeof(line), "%s\n", cur->username);
        strncat(buf, line, bufsize - strlen(buf) - 1);
        cur = cur->next;
    }
    if (buf[0] == '\0') {
        strncpy(buf, "[no users]\n", bufsize - 1);
        buf[bufsize - 1] = '\0';
    }
}

void list_all_rooms(struct node *head, char *buf, size_t bufsize) {
    buf[0] = '\0';
    char used[MAX_ROOMS_PER_USER * 8][MAX_NAME_LEN];
    int used_count = 0;

    struct node *cur = head;
    while (cur != NULL) {
        for (int i = 0; i < cur->room_count; i++) {
            const char *room = cur->rooms[i];
            bool seen = false;
            for (int j = 0; j < used_count; j++) {
                if (strcmp(used[j], room) == 0) {
                    seen = true;
                    break;
                }
            }
            if (!seen && used_count < (int)(sizeof(used)/sizeof(used[0]))) {
                strncpy(used[used_count], room, MAX_NAME_LEN - 1);
                used[used_count][MAX_NAME_LEN - 1] = '\0';
                used_count++;
            }
        }
        cur = cur->next;
    }

    for (int i = 0; i < used_count; i++) {
        char line[64];
        snprintf(line, sizeof(line), "%s\n", used[i]);
        strncat(buf, line, bufsize - strlen(buf) - 1);
    }

    if (buf[0] == '\0') {
        strncpy(buf, "[no rooms]\n", bufsize - 1);
        buf[bufsize - 1] = '\0';
    }
}

/*************** Cleanup ****************/

void free_user_list(struct node *head) {
    struct node *cur = head;
    while (cur != NULL) {
        struct node *next = cur->next;
        free(cur);
        cur = next;
    }
}

