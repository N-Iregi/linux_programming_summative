#ifndef NET_UTIL_H
#define NET_UTIL_H

#include <stddef.h>

#define RECV_CLOSED (-1)	/* the peer closed the connection */
#define RECV_ERROR (-2)		/* socket error or receive timeout */

int send_all(int fd, const char *text);
int send_line(int fd, const char *fmt, ...);
int recv_line(int fd, char *buf, size_t size);

#endif /* NET_UTIL_H */
