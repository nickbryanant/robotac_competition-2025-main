#include "utils.h"
// #include "types.h" - Already included via definitions.h
#include <stdint.h>

uint8_t findMin(uint8_t *arr, uint8_t size) {
  uint8_t min = 255;
  for (uint8_t i = 0; i < size; i++) {
    if (arr[i] < min && arr[i] != 0) // Ignore zero
      min = arr[i];
  }
  return min;
}

void resetArray(uint8_t *arr, uint8_t size, uint8_t value) {
  for (uint8_t i = 0; i < size; i++) {
    arr[i] = value;
  }
}

FlameColor toggleColor(FlameColor curr) { return curr == Blue ? Red : Blue; }

void initVisitedMatrix(Node matrix[MAP_SIZE][MAP_SIZE]) {
  for (int i = 0; i < MAP_SIZE; i++) {
    for (int j = 0; j < MAP_SIZE; j++) {
      // Mark for unvisited as -2
      matrix[i][j].x = -2;
      matrix[i][j].y = -2;
    }
  }
}

void initQueue(Queue *q) {
  q->size = 0;
  q->popIndex = 0;
  q->pushIndex = 0;
}

Node popQueue(Queue *q) {
  if (q->size == 0)
    ALGO_LOG("Error: queue is currently empty and tried to be pop.\n");
  if (q->popIndex >= Q_SIZE)
    q->popIndex -= Q_SIZE;
  Node temp;
  temp.x = q->arr[q->popIndex].x;
  temp.y = q->arr[q->popIndex].y;
  q->size--;
  q->popIndex++;
  return temp;
}

void pushQueue(Queue *q, uint8_t x, uint8_t y) {
  if (q->size >= Q_SIZE)
    ALGO_LOG("Error: trying to push to FULL queue\n");
  if (q->pushIndex >= Q_SIZE)
    q->pushIndex -= Q_SIZE;
  q->arr[q->pushIndex].x = x;
  q->arr[q->pushIndex].y = y;
  q->size++;
  q->pushIndex++;
}

void initStack(Stack *q) {
  q->size = 0;
  q->popIndex = 0;
  q->pushIndex = 0;
}

Node popStack(Stack *q) {
  if (q->size == 0)
    ALGO_LOG("Error: stack is currently empty and tried to be pop.\n");
  Node temp;
  temp.x = q->arr[q->popIndex].x;
  temp.y = q->arr[q->popIndex].y;
  q->size--;
  q->popIndex--;
  q->pushIndex--;
  return temp;
}

void pushStack(Stack *q, uint8_t x, uint8_t y) {
  if (q->size >= Q_SIZE)
    ALGO_LOG("Error: trying to push to FULL stack\n");
  q->arr[q->pushIndex].x = x;
  q->arr[q->pushIndex].y = y;
  q->size++;
  q->pushIndex++;
  q->popIndex = q->pushIndex - 1; // Pops the element on top
}

void printInstruction(BotInstruction *arr, uint8_t size) {
  for (int i = 0; i < size; i++) {
    ALGO_LOG("%d ", arr[i]);
  }
  ALGO_LOG("\n");
}

void printMap(FlameColor map[MAP_SIZE][MAP_SIZE]) {
  FlameColor mapCopy[MAP_SIZE][MAP_SIZE];
  memcpy(mapCopy, map, sizeof(FlameColor) * MAP_SIZE * MAP_SIZE);
  transposeMatrix(mapCopy);
  for (int i = 0; i < MAP_SIZE; i++) {
    for (int j = 0; j < MAP_SIZE; j++) {
      ALGO_LOG("%d ", mapCopy[i][j]);
    }
    ALGO_LOG("\n");
  }
}

void transposeMatrix(FlameColor map[MAP_SIZE][MAP_SIZE]) {
  for (int i = 1; i < MAP_SIZE; i++) {
    for (int j = 0; j < i; j++) {
      FlameColor temp = map[i][j];
      map[i][j] = map[j][i];
      map[j][i] = temp;
    }
  }
}
