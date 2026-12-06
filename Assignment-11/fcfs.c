#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MAX_NAME 50
#define MAX_LINE 200
#define HASH_SIZE 101

#define STATE_READY 0
#define STATE_RUNNING 1
#define STATE_WAITING 2
#define STATE_TERMINATED 3

typedef struct pcb {
  int pid;
  char name[MAX_NAME + 1];
  int burst_time;
  int io_start_time;
  int io_duration;
  int executed_time;
  int io_remaining;
  int state;
  int kill_time;
  int killed;
  int completion_time;
  struct pcb *next;
  struct pcb *hash_next;
  struct pcb *all_next;
} pcb;

typedef struct queue {
  pcb *head;
  pcb *tail;
} queue;

pcb *hash_table[HASH_SIZE];
pcb *all_head = NULL;
pcb *all_tail = NULL;
pcb *running_process = NULL;
queue ready_queue;
queue waiting_queue;
queue terminated_queue;
int current_time = 0;
int process_count = 0;
int terminated_count = 0;
int killed_count = 0;


int hash_index(int pid) {

  return (unsigned int)pid % HASH_SIZE;

}

pcb *find_process(int pid) {

  pcb *current = hash_table[hash_index(pid)];

  while (current != NULL && current->pid != pid) {
    current = current->hash_next;
  }
  return current;
}

void enqueue(queue *selected_queue, pcb *process) {
  process->next = NULL;
  if (selected_queue->tail == NULL) {
    selected_queue->head = process;
  }
  else {
    selected_queue->tail->next = process;
  }
  selected_queue->tail = process;
}

pcb *dequeue(queue *selected_queue) {
  pcb *process = selected_queue->head;
  if (process != NULL) {
    selected_queue->head = process->next;
    if (selected_queue->head == NULL) {
      selected_queue->tail = NULL;
    }
  }
  return process;
}

void remove_from_queue(queue *selected_queue, pcb *process) {
  pcb *previous = NULL;
  pcb *current = selected_queue->head;
  while (current != process) {
    previous = current;
    current = current->next;
  }
  if (previous == NULL) {
    selected_queue->head = process->next;
  }
  else {
    previous->next = process->next;
  }
  if (selected_queue->tail == process) {
    selected_queue->tail = previous;
  }
}

void add_process(const char name[], int pid, int burst_time, int io_start_time, int io_duration) {
  pcb *process = calloc(1, sizeof(pcb));
  if (process == NULL) {
    printf("Memory allocation failed.\n");
    return;
  }
  process->pid = pid;
  snprintf(process->name, sizeof(process->name), "%s", name);
  process->burst_time = burst_time;
  process->io_start_time = io_start_time;
  process->io_duration = io_duration;
  process->kill_time = -1;
  process->state = STATE_READY;
  process->hash_next = hash_table[hash_index(pid)];
  hash_table[hash_index(pid)] = process;
  if (all_tail == NULL) {
    all_head = process;
  }
  else {
    all_tail->all_next = process;
  }
  all_tail = process;
  enqueue(&ready_queue, process);
  process_count++;
}

void read_input() {
  char line[MAX_LINE];
  char word[MAX_NAME + 1];
  char name[MAX_NAME + 1];
  int pid;
  int burst_time;
  int io_start_time;
  int io_duration;
  int kill_time;
  pcb *process;
  while (fgets(line, sizeof(line), stdin) != NULL) {
    line[strcspn(line, "\r\n")] = '\0';
    if (sscanf(line, "%50s", word) != 1) {
      continue;
    }
    if (strcmp(word, "KILL") == 0 || strcmp(word, "kill") == 0) {
      if (sscanf(line, "%*s %d %d", &pid, &kill_time) != 2 || kill_time < 0 || find_process(pid) == NULL) {
        printf("Invalid KILL event: %s\n", line);
        continue;
      }
      process = find_process(pid);
      if (process->kill_time == -1 || kill_time < process->kill_time) {
        process->kill_time = kill_time;
      }
    }
    else if (sscanf(line, "%50s %d %d %d %d", name, &pid, &burst_time, &io_start_time, &io_duration) != 5 || pid < 1 || burst_time < 1 || io_start_time < 0 || io_duration < 0 || find_process(pid) != NULL) {
      printf("Invalid process line: %s\n", line);
    }
    else {
      add_process(name, pid, burst_time, io_start_time, io_duration);
    }
  }
}

void terminate_process(pcb *process) {
  process->state = STATE_TERMINATED;
  process->completion_time = current_time;
  enqueue(&terminated_queue, process);
  terminated_count++;
}

void kill_process(pcb *process) {
  if (process->state == STATE_READY) {
    remove_from_queue(&ready_queue, process);
  }
  else if (process->state == STATE_WAITING) {
    remove_from_queue(&waiting_queue, process);
  }
  else {
    running_process = NULL;
  }
  process->killed = 1;
  killed_count++;
  terminate_process(process);
  printf("Time %d: %s (%d) killed.\n", current_time, process->name, process->pid);
}

void run_scheduler() {
  pcb *current;
  pcb *next_process;
  while (terminated_count < process_count) {
    for (current = all_head; current != NULL; current = current->all_next) {
      if (current->kill_time == current_time && current->state != STATE_TERMINATED) {
        kill_process(current);
      }
    }
    if (terminated_count == process_count) {
      break;
    }
    if (running_process == NULL) {
      running_process = dequeue(&ready_queue);
      if (running_process != NULL) {
        running_process->state = STATE_RUNNING;
      }
    }
    if (running_process == NULL) {
      printf("Time %d to %d: CPU idle.\n", current_time, current_time + 1);
    }
    else {
      printf("Time %d to %d: %s (%d) running.\n", current_time, current_time + 1, running_process->name, running_process->pid);
    }
    sleep(1);
    current_time++;
    if (running_process != NULL) {
      running_process->executed_time++;
    }
    for (current = waiting_queue.head; current != NULL; current = next_process) {
      next_process = current->next;
      current->io_remaining--;
      if (current->io_remaining == 0) {
        remove_from_queue(&waiting_queue, current);
        current->state = STATE_READY;
        enqueue(&ready_queue, current);
        printf("Time %d: %s (%d) finished I/O.\n", current_time, current->name, current->pid);
      }
    }
    if (running_process != NULL && running_process->executed_time == running_process->burst_time) {
      printf("Time %d: %s (%d) finished.\n", current_time, running_process->name, running_process->pid);
      terminate_process(running_process);
      running_process = NULL;
    }
    else if (running_process != NULL && running_process->io_duration > 0 && running_process->executed_time == running_process->io_start_time) {
      running_process->state = STATE_WAITING;
      running_process->io_remaining = running_process->io_duration;
      enqueue(&waiting_queue, running_process);
      printf("Time %d: %s (%d) started I/O for %d units.\n", current_time, running_process->name, running_process->pid, running_process->io_duration);
      running_process = NULL;
    }
  }
}

void display_results() {
  pcb *current;
  int turnaround;
  int waiting;
  /* remove all processes from the terminated queue */
  while (dequeue(&terminated_queue) != NULL) {
  }
  printf("\n%-5s %-12s %-5s %-4s ", "PID", "Name", "CPU", "IO");
  if (killed_count > 0) {
    printf("%-12s ", "Status");
  }
  printf("%-11s %s\n", "Turnaround", "Waiting");
  for (current = all_head; current != NULL; current = current->all_next) {
    printf("%-5d %-12s %-5d %-4d ", current->pid, current->name, current->burst_time, current->io_duration);
    turnaround = current->completion_time;
    if (current->killed) {
      waiting = turnaround - current->executed_time;
      printf("KILLED at %-2d ", current->completion_time);
    }
    else {
      waiting = turnaround - current->burst_time;
      if (killed_count > 0) {
        printf("%-12s ", "OK");
      }
    }
    printf("%-11d %d\n", turnaround, waiting);
  }
}

void release_memory() {
  pcb *current = all_head;
  pcb *next_process;
  while (current != NULL) {
    next_process = current->all_next;
    free(current);
    current = next_process;
  }
}

int main() {
  read_input();
  if (process_count == 0) {
    printf("No processes entered.\n");
    return 1;
  }
  run_scheduler();
  display_results();
  release_memory(); 
  return 0;
}