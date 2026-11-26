/*
 * client.c - TCP client for the university event registration system
 *
 * Usage: ./client [server_ip] [port]      (default 127.0.0.1 8080)
 *
 * Built on the two-thread echo client: a background thread receives
 * everything the server sends (replies AND server notices such as
 * "event is now full"), while the main thread reads the keyboard and
 * sends requests. After each request the main thread waits until the
 * receiver thread reports that the reply has arrived, so the output
 * stays in a readable order.
 *
 * The client reads standard input, so it can also be scripted:
 *   printf 'S1001\n101\n0\n' | ./client
 */
#include <arpa/inet.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <unistd.h>
#include "net_util.h"
#include "protocol.h"

/* State shared by the main thread and the receiver thread */
static pthread_mutex_t state_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t reply_cond = PTHREAD_COND_INITIALIZER;
static int reply_ready;		/* a complete reply has arrived */
static int reply_ok;		/* 1 = "OK", 0 = "ERR" */
static int lost;		/* the connection is gone */
static int in_menu;		/* student is logged in and using the menu */
static int quitting;		/* student asked to leave */

/**
 * set_flag - change one shared flag safely
 * @flag: the flag
 * @value: new value
 */
static void set_flag(int *flag, int value)
{
	pthread_mutex_lock(&state_lock);
	*flag = value;
	pthread_mutex_unlock(&state_lock);
}

/**
 * finish_reply - tell the main thread that the reply is complete
 * @ok: 1 for a success reply, 0 for an error reply
 */
static void finish_reply(int ok)
{
	pthread_mutex_lock(&state_lock);
	reply_ok = ok;
	reply_ready = 1;
	pthread_cond_signal(&reply_cond);
	pthread_mutex_unlock(&state_lock);
}

/**
 * wait_reply - block until the receiver thread has a complete reply
 *
 * Return: 0 for OK, 1 for ERR, -1 if the connection was lost
 */
static int wait_reply(void)
{
	int ok, gone;

	pthread_mutex_lock(&state_lock);
	while (!reply_ready)
		pthread_cond_wait(&reply_cond, &state_lock);
	reply_ready = 0;
	ok = reply_ok;
	gone = lost;
	pthread_mutex_unlock(&state_lock);
	if (gone)
		return (-1);
	return (ok ? 0 : 1);
}

/**
 * process_reply - print one line received from the server
 * @line: the line
 *
 * OK / ERR / END lines finish a reply. NOTICE lines can arrive at any
 * time and do not belong to a request.
 */
static void process_reply(const char *line)
{
	char name[LINE_SIZE];
	int id, capacity, used;

	if (strncmp(line, "NOTICE ", 7) == 0)
		printf("\n[NOTICE] %s\n", line + 7);
	else if (strcmp(line, "EVENTS") == 0)
		printf("\n%-6s %-24s %-9s %-11s %s\n", "ID", "Event",
		       "Capacity", "Registered", "Available");
	else if (sscanf(line, "EVENT %d|%63[^|]|%d|%d", &id, name,
			&capacity, &used) == 4)
		printf("%-6d %-24s %-9d %-11d %d\n", id, name, capacity,
		       used, capacity - used);
	else if (strcmp(line, "END") == 0)
	{
		printf("\n");
		finish_reply(1);
	}
	else if (strncmp(line, "OK ", 3) == 0)
	{
		printf("[SUCCESS] %s\n", line + 3);
		finish_reply(1);
	}
	else if (strncmp(line, "ERR ", 4) == 0)
	{
		printf("[ERROR] %s\n", line + 4);
		finish_reply(0);
	}
	fflush(stdout);
}

/**
 * receive_messages - thread routine: receive everything from the server
 * @socket_ptr: pointer to the connected socket
 *
 * When the connection closes, the main thread is woken up. If the
 * student was in the menu (not leaving), the server went away
 * unexpectedly, so the client reports it and stops.
 *
 * Return: NULL
 */
static void *receive_messages(void *socket_ptr)
{
	int sock = *(int *)socket_ptr;
	char line[LINE_SIZE];
	int exit_now;

	while (recv_line(sock, line, sizeof(line)) >= 0)
		process_reply(line);
	pthread_mutex_lock(&state_lock);
	lost = 1;
	reply_ready = 1;
	pthread_cond_signal(&reply_cond);
	exit_now = in_menu && !quitting;
	pthread_mutex_unlock(&state_lock);
	if (exit_now)
	{
		printf("\n[ERROR] Connection to server lost.\n");
		fflush(stdout);
		exit(1);
	}
	return (NULL);
}

/**
 * connect_server - open a TCP connection to the server
 * @host: server IPv4 address
 * @port: server port
 *
 * Return: connected socket, or -1 on error
 */
static int connect_server(const char *host, int port)
{
	struct sockaddr_in serv_addr;
	int sock = socket(AF_INET, SOCK_STREAM, 0);

	if (sock < 0)
	{
		printf("\nSocket creation error \n");
		return (-1);
	}
	memset(&serv_addr, 0, sizeof(serv_addr));
	serv_addr.sin_family = AF_INET;
	serv_addr.sin_port = htons(port);
	if (inet_pton(AF_INET, host, &serv_addr.sin_addr) <= 0)
	{
		printf("\nInvalid address/ Address not supported \n");
		close(sock);
		return (-1);
	}
	if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0)
	{
		printf("\nConnection Failed \n");
		close(sock);
		return (-1);
	}
	return (sock);
}

/**
 * read_input - show a prompt and read one line from the keyboard
 * @prompt: text shown to the student
 * @buf: where the input is stored
 * @size: size of buf
 *
 * When input comes from a script (not a terminal), the line is echoed
 * so the demo output reads like a real session.
 *
 * Return: 1 on success, 0 at end of input
 */
static int read_input(const char *prompt, char *buf, size_t size)
{
	printf("%s", prompt);
	fflush(stdout);
	if (fgets(buf, (int)size, stdin) == NULL)
	{
		printf("\n");
		return (0);
	}
	buf[strcspn(buf, "\r\n")] = '\0';
	if (!isatty(STDIN_FILENO))
		printf("%s\n", buf);
	return (1);
}

/**
 * login - ask for the student ID and authenticate
 * @sock: server socket
 * @id: where the student ID is stored
 * @size: size of id
 *
 * Return: 0 if authenticated, -1 otherwise
 */
static int login(int sock, char *id, size_t size)
{
	if (wait_reply() != 0)		/* server greeting */
		return (-1);
	if (!read_input("Enter student ID: ", id, size))
		return (-1);
	if (send_line(sock, "LOGIN %s", id) < 0)
		return (-1);
	if (wait_reply() != 0)
	{
		printf("Authentication failed. Closing connection.\n");
		return (-1);
	}
	return (0);
}

/**
 * run_session - event menu loop after a successful login
 * @sock: server socket
 * @id: student ID
 *
 * Any text other than "0" and "L" is sent as an event ID. The server
 * checks it and replies with success or the reason for refusal
 * (unknown event, duplicate, full event).
 */
static void run_session(int sock, const char *id)
{
	char input[LINE_SIZE];

	set_flag(&in_menu, 1);
	send_line(sock, "LIST");
	if (wait_reply() < 0)
		return;
	while (read_input("Event ID to register (L = list, 0 = exit): ",
			  input, sizeof(input)))
	{
		if (strcmp(input, "0") == 0)
			break;
		if (strcasecmp(input, "L") == 0)
			send_line(sock, "LIST");
		else
			send_line(sock, "REGISTER %s", input);
		if (wait_reply() < 0)
			return;
	}
	set_flag(&quitting, 1);
	send_line(sock, "QUIT");
	wait_reply();
	printf("Registration session closed. Goodbye, %s.\n", id);
}

/**
 * main - run the client
 * @argc: argument count
 * @argv: optional server IP and port
 *
 * Return: 0 on success, 1 on error
 */
int main(int argc, char *argv[])
{
	const char *host = argc > 1 ? argv[1] : "127.0.0.1";
	int port = argc > 2 ? atoi(argv[2]) : PORT;
	pthread_t recv_thread;
	char id[LINE_SIZE];
	int sock, status;

	sock = connect_server(host, port);
	if (sock < 0)
		return (1);
	if (pthread_create(&recv_thread, NULL, receive_messages, &sock) != 0)
	{
		perror("Failed to create receive thread");
		close(sock);
		return (1);
	}
	status = login(sock, id, sizeof(id));
	if (status == 0)
		run_session(sock, id);
	shutdown(sock, SHUT_RDWR);	/* wakes the receiver thread */
	pthread_join(recv_thread, NULL);
	close(sock);
	return (status == 0 ? 0 : 1);
}
