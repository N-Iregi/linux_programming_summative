#ifndef EVENTS_H
#define EVENTS_H

#include <stddef.h>

/* result codes of events_register() */
enum reg_result
{
	REG_OK,
	REG_NO_EVENT,
	REG_DUPLICATE,
	REG_FULL
};

void events_load(void);
int events_format(char *buf, size_t size);
int events_register(const char *student, int event_id, int *left);
void events_summary(void);

#endif /* EVENTS_H */
