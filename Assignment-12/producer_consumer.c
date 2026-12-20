#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>

/* stdio.h already declares remove(const char *), so rename ours internally */
#define remove removeElement
#define MAX_THREADS 10

typedef struct {
    int *data;
    int capacity, front, rear, count;
    pthread_mutex_t mutex;
    pthread_cond_t not_full, not_empty;
} Buffer;

typedef struct {
    const int *values;              /* this producer's slice of the input */
    int length;
} ProducerArg;

typedef struct {
    long long count, sum;           /* per-consumer results */
} ConsumerArg;

static Buffer buffer;
static int totalElements;           /* N */
static int removedElements;         /* protected by buffer.mutex */
static long long consumedCount;     /* written by main after each join */
static long long consumedSum;

static void initializeBuffer(int capacity)
{
    buffer.data = malloc((size_t)capacity * sizeof *buffer.data);
    if (buffer.data == NULL) {
        fprintf(stderr, "Memory allocation failed\n");
        exit(EXIT_FAILURE);
    }
    buffer.capacity = capacity;
    buffer.front = buffer.rear = buffer.count = 0;

    if (pthread_mutex_init(&buffer.mutex, NULL) != 0 ||
        pthread_cond_init(&buffer.not_full, NULL) != 0 ||
        pthread_cond_init(&buffer.not_empty, NULL) != 0) {
        fprintf(stderr, "Synchronization initialization failed\n");
        exit(EXIT_FAILURE);
    }
}

static void insert(int value)
{
    pthread_mutex_lock(&buffer.mutex);

    while (buffer.count == buffer.capacity)
        pthread_cond_wait(&buffer.not_full, &buffer.mutex);

    buffer.data[buffer.rear] = value;
    buffer.rear = (buffer.rear + 1) % buffer.capacity;
    buffer.count++;

    pthread_cond_signal(&buffer.not_empty);
    pthread_mutex_unlock(&buffer.mutex);
}

/* Returns the next element, or -1 once all N elements have been removed.
   -1 is a safe marker because every input value is positive. */
static int remove(void)
{
    pthread_mutex_lock(&buffer.mutex);

    while (buffer.count == 0 && removedElements < totalElements)
        pthread_cond_wait(&buffer.not_empty, &buffer.mutex);

    if (removedElements == totalElements) {
        pthread_mutex_unlock(&buffer.mutex);
        return -1;
    }

    int value = buffer.data[buffer.front];
    buffer.front = (buffer.front + 1) % buffer.capacity;
    buffer.count--;
    removedElements++;

    /* Last element taken: wake every waiting consumer so it can exit */
    if (removedElements == totalElements)
        pthread_cond_broadcast(&buffer.not_empty);

    pthread_cond_signal(&buffer.not_full);
    pthread_mutex_unlock(&buffer.mutex);
    return value;
}

static void *produce(void *arg)
{
    ProducerArg *p = arg;
    for (int i = 0; i < p->length; i++)
        insert(p->values[i]);
    return NULL;
}

static void *consume(void *arg)
{
    ConsumerArg *c = arg;
    int value;
    while ((value = remove()) != -1) {
        c->count++;
        c->sum += value;
    }
    return NULL;
}

static void destroyBuffer(void)
{
    pthread_mutex_destroy(&buffer.mutex);
    pthread_cond_destroy(&buffer.not_full);
    pthread_cond_destroy(&buffer.not_empty);
    free(buffer.data);
    buffer.data = NULL;
}

int main(void)
{
    int n, p, c, s;

    if (scanf("%d %d %d %d", &n, &p, &c, &s) != 4 ||
        n < 1 || n > 100000 || p < 1 || p > MAX_THREADS ||
        c < 1 || c > MAX_THREADS || s < 1 || s > 1000) {
        fprintf(stderr, "Invalid N, P, C or S\n");
        return EXIT_FAILURE;
    }

    int *input = malloc((size_t)n * sizeof *input);
    if (input == NULL) {
        fprintf(stderr, "Memory allocation failed\n");
        return EXIT_FAILURE;
    }
    for (int i = 0; i < n; i++) {
        if (scanf("%d", &input[i]) != 1 || input[i] <= 0) {
            fprintf(stderr, "Input values must be positive integers\n");
            free(input);
            return EXIT_FAILURE;
        }
    }

    totalElements = n;
    initializeBuffer(s);

    pthread_t producers[MAX_THREADS], consumers[MAX_THREADS];
    ProducerArg producerArgs[MAX_THREADS];
    ConsumerArg consumerArgs[MAX_THREADS] = {{0, 0}};

    /* Split N elements among P producers; the first N % P get one extra */
    int start = 0;
    for (int i = 0; i < p; i++) {
        producerArgs[i].values = input + start;
        producerArgs[i].length = n / p + (i < n % p ? 1 : 0);
        start += producerArgs[i].length;

        if (pthread_create(&producers[i], NULL, produce, &producerArgs[i]) != 0) {
            fprintf(stderr, "Could not create producer thread\n");
            return EXIT_FAILURE;    /* process exit releases everything */
        }
    }
    for (int i = 0; i < c; i++) {
        if (pthread_create(&consumers[i], NULL, consume, &consumerArgs[i]) != 0) {
            fprintf(stderr, "Could not create consumer thread\n");
            return EXIT_FAILURE;
        }
    }

    for (int i = 0; i < p; i++)
        pthread_join(producers[i], NULL);
    for (int i = 0; i < c; i++) {
        pthread_join(consumers[i], NULL);
        consumedCount += consumerArgs[i].count;
        consumedSum += consumerArgs[i].sum;
    }

    printf("Total elements consumed: %lld\n", consumedCount);
    printf("Sum of elements: %lld\n", consumedSum);

    destroyBuffer();
    free(input);
    return 0;
}
