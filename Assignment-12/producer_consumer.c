#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#define remove removeItem  

int *buffer, *input;
int capacity, front = 0, rear = 0, count = 0;
int N, P, C, taken = 0, consumed = 0;
long long sum = 0;

pthread_mutex_t mutex;
pthread_cond_t not_full, not_empty;

void initializeBuffer(int size) {
    capacity = size;
    buffer = malloc(size * sizeof(int));
    pthread_mutex_init(&mutex, NULL);
    pthread_cond_init(&not_full, NULL);
    pthread_cond_init(&not_empty, NULL);
}

void insert(int value) {
    pthread_mutex_lock(&mutex);
    while (count == capacity)
        pthread_cond_wait(&not_full, &mutex);

    buffer[rear] = value;
    rear = (rear + 1) % capacity;
    count++;

    pthread_cond_signal(&not_empty);
    pthread_mutex_unlock(&mutex);
}

int remove(void) {
    pthread_mutex_lock(&mutex);
    while (count == 0 && taken < N)
        pthread_cond_wait(&not_empty, &mutex);

    if (taken == N) {
        pthread_mutex_unlock(&mutex);
        return -1;
    }

    int value = buffer[front];
    front = (front + 1) % capacity;
    count--;
    taken++;
    consumed++;
    sum += value;

    if (taken == N)
        pthread_cond_broadcast(&not_empty);   

    pthread_cond_signal(&not_full);
    pthread_mutex_unlock(&mutex);
    return value;
}

void *produce(void *arg) {
    int id = *(int *)arg;
    for (int i = id; i < N; i += P)
        insert(input[i]);
    return NULL;
}

void *consume(void *arg) {
    while (remove() != -1)
        ;
    return NULL;
}

void destroyBuffer(void) {
    pthread_mutex_destroy(&mutex);
    pthread_cond_destroy(&not_full);
    pthread_cond_destroy(&not_empty);
    free(buffer);
}

int main() {
    int S, id[10];
    pthread_t prod[10], cons[10];

    if (scanf("%d %d %d %d", &N, &P, &C, &S) != 4 || N < 1 || N > 100000 ||
        P < 1 || P > 10 || C < 1 || C > 10 || S < 1 || S > 1000)
        return 1;

    input = malloc(N * sizeof(int));
    for (int i = 0; i < N; i++)
        if (scanf("%d", &input[i]) != 1 || input[i] <= 0)
            return 1;

    initializeBuffer(S);

    for (int i = 0; i < P; i++) {
        id[i] = i;
        pthread_create(&prod[i], NULL, produce, &id[i]);
    }
    for (int i = 0; i < C; i++)
        pthread_create(&cons[i], NULL, consume, NULL);

    for (int i = 0; i < P; i++)
        pthread_join(prod[i], NULL);
    for (int i = 0; i < C; i++)
        pthread_join(cons[i], NULL);

    printf("Total elements consumed: %d\n", consumed);
    printf("Sum of elements: %lld\n", sum);

    destroyBuffer();
    free(input);
    return 0;
}
