#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HASH_SIZE 2003

typedef struct Node {
    int key;
    char data[100];
    struct Node *previousNode;
    struct Node *nextNode;
    struct Node *hashNextNode;     
} Node;

int capacity = 0;
int currentSize = 0;
Node *head = NULL;                  
Node *tail = NULL;                  
Node *hashMap[HASH_SIZE];           

int getHashIndex(int key) {
    return ((key % HASH_SIZE) + HASH_SIZE) % HASH_SIZE;
}

Node *findNode(int key) {
    Node *current = hashMap[getHashIndex(key)];
    while (current != NULL) {
        if (current->key == key){
            return current;
        }
        current = current->hashNextNode;
    }
    return NULL;
}

void addToHashMap(Node *node) {
    int index = getHashIndex(node->key);
    node->hashNextNode = hashMap[index];
    hashMap[index] = node;
}

void removeFromHashMap(Node *node) {
    int index = getHashIndex(node->key);
    Node *current = hashMap[index];
    Node *previous = NULL;
    while (current != NULL) {
        if (current == node) {
            if (previous == NULL){
                hashMap[index] = current->hashNextNode;
            } else {
                previous->hashNextNode = current->hashNextNode;
            }
            return;
        }
        previous = current;
        current = current->hashNextNode;
    }
}

void removeFromQueue(Node *node) {
    if (node->previousNode != NULL){
        node->previousNode->nextNode = node->nextNode;
    } else {
        head = node->nextNode;
    }

    if (node->nextNode != NULL){
        node->nextNode->previousNode = node->previousNode;
    } else {
        tail = node->previousNode;
    }
}

void addToFront(Node *node) {
    node->previousNode = NULL;
    node->nextNode = head;
    if (head != NULL){
        head->previousNode = node;
    }
    head = node;
    if (tail == NULL){
        tail = node;
    }
}

void createCache(int cacheCapacity) {
    capacity = cacheCapacity;
    currentSize = 0;
    head = tail = NULL;
    memset(hashMap, 0, sizeof(hashMap));
}

char *get(int key) {
    Node *node = findNode(key);
    if (node == NULL){
        return NULL;
    }
    removeFromQueue(node);
    addToFront(node);
    return node->data;
}

void put(int key, char *value) {
    Node *node = findNode(key);

    if (node != NULL) {             
        strcpy(node->data, value);
        removeFromQueue(node);
        addToFront(node);
        return;
    }

    if (currentSize == capacity) {
        Node *leastUsed = tail;
        removeFromQueue(leastUsed);
        removeFromHashMap(leastUsed);
        free(leastUsed);
        currentSize--;
    }

    node = (Node *)malloc(sizeof(Node));
    node->key = key;
    strcpy(node->data, value);
    addToFront(node);
    addToHashMap(node);
    currentSize++;
}

int main() {
    char command[20];

    while (scanf("%s", command) == 1) {
        if (strcmp(command, "createCache") == 0) {
            int size;
            scanf("%d", &size);
            createCache(size);
        }
        else if (strcmp(command, "put") == 0) {
            int key;
            char value[100];
            scanf("%d %s", &key, value);
            put(key, value);
        }
        else if (strcmp(command, "get") == 0) {
            int key;
            scanf("%d", &key);
            char *result = get(key);
            if (result != NULL) printf("%s\n", result);
            else printf("NULL\n");
        }
        else if (strcmp(command, "exit") == 0) {
            break;
        }
    }
    return 0;
}