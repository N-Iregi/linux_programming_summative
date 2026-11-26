/*
 * net_util.c - small socket helpers used by the client and the server
 *
 * TCP is a byte stream: one send() can arrive split into several
 * recv() calls. These helpers hide that, so the rest of the program
 * can work with whole lines.
 */
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include "net_util.h"
#include "protocol.h"

/**
 * send_all - send a whole string, even if send() sends only part of it
 * @fd: socket descriptor
 * @text: 0-terminated string to send
 *
 * MSG_NOSIGNAL stops the program from being killed by SIGPIPE when the
 * peer has already closed the connection.
 *
 * Return: 0 on success, -1 on error
 */
int send_all(int fd, const char *text)
{
	size_t len = strlen(text), sent = 0;
	ssize_t n;

	while (sent < len)
	{
		n = send(fd, text + sent, len - sent, MSG_NOSIGNAL);
		if (n < 0)
		{
			if (errno == EINTR)
				continue;
			return (-1);
		}
		sent += (size_t)n;
	}
	return (0);
}

/**
 * send_line - format a message and send it as one line
 * @fd: socket descriptor
 * @fmt: printf-style format
 *
 * Return: 0 on success, -1 on error
 */
int send_line(int fd, const char *fmt, ...)
{
	char buf[LINE_SIZE];
	va_list ap;
	int len;

	va_start(ap, fmt);
	len = vsnprintf(buf, sizeof(buf) - 1, fmt, ap);
	va_end(ap);
	if (len < 0)
		return (-1);
	/* vsnprintf returns the wanted length, so cut it if it was long */
	if ((size_t)len > sizeof(buf) - 2)
		len = (int)sizeof(buf) - 2;
	buf[len] = '\n';
	buf[len + 1] = '\0';
	return (send_all(fd, buf));
}

/**
 * recv_line - read one line from a socket
 * @fd: socket descriptor
 * @buf: where the line is stored (without '\n' or '\r')
 * @size: size of buf
 *
 * Reads one byte at a time. This is simple and correct, and fast enough
 * for short command lines.
 *
 * Return: line length (0 for an empty line), RECV_CLOSED if the peer
 * closed the connection, RECV_ERROR on error or timeout (see errno)
 */
int recv_line(int fd, char *buf, size_t size)
{
	size_t len = 0;
	ssize_t n;
	char c;

	while (len < size - 1)
	{
		n = recv(fd, &c, 1, 0);
		if (n == 0)
			return (RECV_CLOSED);
		if (n < 0)
		{
			if (errno == EINTR)
				continue;
			return (RECV_ERROR);
		}
		if (c == '\n')
			break;
		if (c != '\r')
			buf[len++] = c;
	}
	buf[len] = '\0';
	return ((int)len);
}
