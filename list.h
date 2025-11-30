#ifndef LIST_H
#define LIST_H

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>

/*
 * Per-user structure:
 *  - username
 *  - socket descriptor
 *  - list of joined rooms
 *  - list of DM connections (by username)
 *  - next pointer
 */

#define MAX_NAME_LEN   30
#define MAX_ROOMS_PER_USER  16
#define MAX_DMS_PER_USER    16

struct node {
    char username[MAX_NAME_LEN];
    int  socket;
    char rooms[MAX_ROOMS_PER_USER][MAX_NAME_LEN];
    int  room_count;
    char dms[MAX_DMS_PER_USER][MAX_NAME_LEN];
    int  dm_count;
    struct node *next;
};

/////////////////// USERLIST //////////////////////////

/* Insert node at the first location (if username not duplicate) */
struct node* insertFirstU(struct node *head, int socket, const char *username);

/* Find a node with given username */
struct node* findU(struct node *head, const char* username);

/* Find a node by socket */
struct node* findUBySocket(struct node *head, int socket);

/* Remove user node by socket; returns new head */
struct node* removeUserBySocket(struct node *head, int socket);

/* Rename a user (change username everywhere for that node) */
bool rename_user(struct node *head, int socket, const char *newname);

/* Remove a username from everyone’s DM lists */
void remove_user_from_all_dms(struct node *head, const char *username);

/* Room operations on a single user node */
bool add_room_to_user(struct node *u, const char *room);
bool remove_room_from_user(struct node *u, const char *room);
bool user_in_room(struct node *u, const char *room);

/* DM operations between users */
bool add_dm_connection(struct node *a, struct node *b);
bool remove_dm_connection(struct node *a, struct node *b);
bool is_dm_connected(struct node *a, struct node *b);

/* Build a string listing all users */
void list_all_users(struct node *head, char *buf, size_t bufsize);

/* Build a string listing all rooms (unique names) */
void list_all_rooms(struct node *head, char *buf, size_t bufsize);

/* Free entire user list and all resources */
void free_user_list(struct node *head);

#endif /* LIST_H */
