/*
 * events.c - event data and registration rules
 *
 * All event data is shared by every client thread, so it is protected
 * by ONE mutex (events_lock). Every function that reads or changes the
 * data takes the lock first and releases it before returning.
 *
 * Why this prevents over-registration: the checks (duplicate? full?)
 * and the update (count + 1) happen inside the same locked section.
 * No other thread can run between the check and the update, so two
 * students can never take the same last place.
 */
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include "events.h"
#include "protocol.h"

/* One university event */
struct event
{
	int id;
	const char *name;
	int capacity;
	int count;			/* places already taken */
	char students[MAX_CAPACITY][ID_LEN];	/* who registered */
};

static struct event events[NUM_EVENTS] = {
	{101, "AI Workshop", 5, 0, {{0}}},
	{102, "Cybersecurity Seminar", 4, 0, {{0}}},
	{103, "Research Conference", 6, 0, {{0}}}
};

static pthread_mutex_t events_lock = PTHREAD_MUTEX_INITIALIZER;

/**
 * find_event - look up an event by ID (caller must hold events_lock)
 * @id: event ID
 *
 * Return: pointer to the event, or NULL if it does not exist
 */
static struct event *find_event(int id)
{
	int i;

	for (i = 0; i < NUM_EVENTS; i++)
	{
		if (events[i].id == id)
			return (&events[i]);
	}
	return (NULL);
}

/**
 * has_student - check if a student is already registered for an event
 * @ev: the event
 * @student: student ID
 *
 * Return: 1 if registered, 0 if not
 */
static int has_student(const struct event *ev, const char *student)
{
	int i;

	for (i = 0; i < ev->count; i++)
	{
		if (strcmp(ev->students[i], student) == 0)
			return (1);
	}
	return (0);
}

/**
 * save_registration - append one registration to the storage file
 * @event_id: event ID
 * @student: student ID
 *
 * Called while events_lock is held, so lines never get mixed up.
 */
static void save_registration(int event_id, const char *student)
{
	FILE *fp = fopen(REG_FILE, "a");

	if (fp == NULL)
		return;
	fprintf(fp, "%d %s\n", event_id, student);
	fclose(fp);
}

/**
 * events_load - restore registrations saved by a previous run
 *
 * Called once at start-up, before any client thread exists.
 */
void events_load(void)
{
	char student[ID_LEN];
	struct event *ev;
	int id;
	FILE *fp = fopen(REG_FILE, "r");

	if (fp == NULL)
		return;
	while (fscanf(fp, "%d %15s", &id, student) == 2)
	{
		ev = find_event(id);
		if (ev == NULL || ev->count >= ev->capacity ||
		    has_student(ev, student))
			continue;
		strcpy(ev->students[ev->count], student);
		ev->count++;
	}
	fclose(fp);
}

/**
 * events_format - write the event list as protocol lines
 * @buf: output buffer
 * @size: size of buf
 *
 * The lock is held only while copying the numbers into buf. The caller
 * sends buf AFTER the lock is released, so a slow client can never
 * block other clients.
 *
 * Return: 0
 */
int events_format(char *buf, size_t size)
{
	size_t off;
	int i;

	off = snprintf(buf, size, "EVENTS\n");
	pthread_mutex_lock(&events_lock);
	for (i = 0; i < NUM_EVENTS && off < size; i++)
	{
		off += snprintf(buf + off, size - off, "EVENT %d|%s|%d|%d\n",
				events[i].id, events[i].name,
				events[i].capacity, events[i].count);
	}
	pthread_mutex_unlock(&events_lock);
	if (off < size)
		snprintf(buf + off, size - off, "END\n");
	return (0);
}

/**
 * events_register - try to register a student for an event
 * @student: student ID
 * @event_id: event the student wants
 * @left: set to the number of free places after the call
 *
 * Capacity rule: count must stay <= capacity. Duplicate rule: a student
 * ID may appear only once in an event. Both are checked under the lock.
 *
 * Return: REG_OK, REG_NO_EVENT, REG_DUPLICATE or REG_FULL
 */
int events_register(const char *student, int event_id, int *left)
{
	struct event *ev;
	int result = REG_OK;

	*left = 0;
	pthread_mutex_lock(&events_lock);
	ev = find_event(event_id);
	if (ev == NULL)
		result = REG_NO_EVENT;
	else if (has_student(ev, student))
		result = REG_DUPLICATE;
	else if (ev->count >= ev->capacity)
		result = REG_FULL;
	else
	{
		/* check and update are one unbroken step */
		strcpy(ev->students[ev->count], student);
		ev->count++;
		save_registration(ev->id, student);
	}
	if (ev != NULL)
		*left = ev->capacity - ev->count;
	pthread_mutex_unlock(&events_lock);
	return (result);
}

/**
 * events_summary - print the final registration counts (used at shutdown)
 */
void events_summary(void)
{
	int i;

	pthread_mutex_lock(&events_lock);
	for (i = 0; i < NUM_EVENTS; i++)
		printf("  Event %d (%s): %d/%d registered\n", events[i].id,
		       events[i].name, events[i].count, events[i].capacity);
	pthread_mutex_unlock(&events_lock);
}
