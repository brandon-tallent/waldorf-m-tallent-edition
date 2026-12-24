/* What every feature file shares. */
#pragma once
#include "label.h"
#include "FreeRTOS.h"
#include "task.h"

/* RAM between the 1.11 objects and the main stack; the linker script gives its place. */
#define FEATURE_RAM __attribute__((section(".feature_ram")))

/* Clears FEATURE_RAM. Runs once, before the tasks. */
void features_init() LABEL(features_init);

/* 1.11's xTaskCreate, which passes no parameter to the task. */
BaseType_t task_create(TaskFunction_t entry, const char *name, uint16_t stack_words, UBaseType_t priority,
		       TaskHandle_t *handle) LABEL(task_create);
/* The running task (FreeRTOS). */
extern "C" void *volatile pxCurrentTCB;

/* Queues an event {code, value, UI_EVT_*} for the App task's main loop unless the queue is full. */
void event_post(uint32_t code, uint32_t value, uint32_t type);
