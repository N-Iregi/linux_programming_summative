#ifndef PROTOCOL_H
#define PROTOCOL_H

/*
 * protocol.h - constants shared by the client and the server
 *
 * Text protocol (one message per line, ended by '\n'):
 *
 *   Client -> Server          Server -> Client
 *   LOGIN <student_id>        OK <message>  |  ERR <message>
 *   LIST                      EVENTS, then one EVENT line per event:
 *                             EVENT <id>|<name>|<capacity>|<registered>
 *                             and finally END
 *   REGISTER <event_id>       OK <message>  |  ERR <message>
 *   QUIT                      OK Goodbye <student_id>
 *
 * The server can also push "NOTICE <message>" lines at any time
 * (for example when an event becomes full).
 */

#define PORT 8080
#define BUFFER_SIZE 1024	/* room for the whole event list */
#define LINE_SIZE 256		/* longest single line we handle */
#define ID_LEN 16		/* student ID, including the '\0' */
#define MAX_CLIENTS 10		/* connections handled at the same time */
#define NUM_EVENTS 3
#define MAX_CAPACITY 10		/* largest capacity an event may have */
#define IDLE_TIMEOUT_SEC 120	/* drop a client that is silent this long */
#define REG_FILE "registrations.txt"

#endif /* PROTOCOL_H */
