// Dalykinė sritis - įterpimas į linked list pradžią.
// Neapsaugant kritinės sekcijos pametami linked list node'ai.

#include <assert.h>
#include <stdio.h>
#include <pthread.h>
#include <stdlib.h>

typedef struct node_t node_t;
typedef int data_t;

struct node_t {
    node_t* next_node;
    data_t data;
};

static node_t* head = NULL;
#ifdef ENABLE_MUTEX
pthread_mutex_t mutex;
#endif // ENABLE_MUTEX

void* thread_fn(void* arg) {
    for (data_t i = 1; i <= 4096; i++) {
        node_t* new_head = malloc(sizeof(node_t));
        new_head->data = i;

        // kritines sekcijos pradzia
#ifdef ENABLE_MUTEX
        pthread_mutex_lock(&mutex);
#endif // ENABLE_MUTEX
        new_head->next_node = head;
        head = new_head;
#ifdef ENABLE_MUTEX
        pthread_mutex_unlock(&mutex);
#endif // ENABLE_MUTEX
        // kritines sekcijos pabaiga
    }
    return NULL;
}

int main() {
    pthread_t thread1, thread2;
#ifdef ENABLE_MUTEX
    printf("Initializing mutex\n");
    assert(!pthread_mutex_init(&mutex, NULL));
#endif // ENABLE_MUTEX
    assert(!pthread_create(&thread1, NULL, thread_fn, NULL));
    assert(!pthread_create(&thread2, NULL, thread_fn, NULL));
    assert(!pthread_join(thread1, NULL));
    assert(!pthread_join(thread2, NULL));
    data_t nodes_freed = 0;
    data_t sum = 0;
    while (head != NULL) {
        node_t* curr = head;
        head = curr->next_node;
        sum += curr->data;
        free(curr);
        nodes_freed++;
    }
    printf("Total nodes freed: %i, sum: %i\n", nodes_freed, sum);
}
