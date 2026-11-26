/*
 * server.c - concurrent TCP university event registration server
 *
 * Built on the multi-threaded echo server: the main thread accepts
 * connections, hands each one to a detached worker thread, and keeps
 * the connected sockets in client_sockets[] protected by clients_mutex.
 *
 * Shared data and the lock that protects it:
 *   - event data  -> events_lock   (inside events.c)
 *   - client list -> clients_mutex (this file)
 *   - log output  -> log_lock      (this file)
 * No function holds two of these locks at the same time.
 *
 * Extras: timestamped logging, idle timeout, graceful shutdown on
 * Ctrl+C, persistent registrations (registrations.txt) and a NOTICE
 * broadcast to logged-in students when an event becomes full.
 */
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include "events.h"
#include "net_util.h"
#include "protocol.h"

/* Everything one worker thread needs to know about its client */
struct session
{
	int fd;
	int slot;			/* index in client_sockets[] */
	int port;
	char ip[INET_ADDRSTRLEN];
	char id[ID_LEN];		/* empty until the student logs in */
};

/* The list of registered students (used for authentication) */
static const char *students[] = {
	"S1001", "S1002", "S1003", "S1004", "S1005", "S1006",
	"S1007", "S1008", "S1009", "S1010", "S1011", "S1012"
};

pthread_mutex_t clients_mutex = PTHREAD_MUTEX_INITIALIZER;
int client_sockets[MAX_CLIENTS];	/* 0 means "free slot" */
char client_ids[MAX_CLIENTS][ID_LEN];	/* "" means "not logged in" */
static int active_clients;
static pthread_mutex_t log_lock = PTHREAD_MUTEX_INITIALIZER;
static volatile sig_atomic_t running = 1;

/**
 * log_msg - print one timestamped line (safe to call from any thread)
 * @fmt: printf-style format
 */
static void log_msg(const char *fmt, ...)
{
	char stamp[16], text[LINE_SIZE];
	struct tm tm_now;
	time_t now = time(NULL);
	va_list ap;

	localtime_r(&now, &tm_now);
	strftime(stamp, sizeof(stamp), "%H:%M:%S", &tm_now);
	va_start(ap, fmt);
	vsnprintf(text, sizeof(text), fmt, ap);
	va_end(ap);
	pthread_mutex_lock(&log_lock);
	printf("[%s] %s\n", stamp, text);
	fflush(stdout);
	pthread_mutex_unlock(&log_lock);
}

/**
 * send_msg_all - send a message to every logged-in client except the sender
 * @message: text to send (must end with '\n')
 * @sender_fd: socket of the student who caused the message
 *
 * Clients that have not logged in are skipped: they are not allowed to
 * see event information.
 */
static void send_msg_all(const char *message, int sender_fd)
{
	int i;

	pthread_mutex_lock(&clients_mutex);
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		if (client_sockets[i] != 0 && client_sockets[i] != sender_fd &&
		    client_ids[i][0] != '\0')
			send_all(client_sockets[i], message);
	}
	pthread_mutex_unlock(&clients_mutex);
}

/**
 * add_client - store a new connection in client_sockets[]
 * @fd: client socket
 *
 * Return: slot number, or -1 if the server is full
 */
static int add_client(int fd)
{
	int i, slot = -1;

	pthread_mutex_lock(&clients_mutex);
	for (i = 0; i < MAX_CLIENTS && slot < 0; i++)
	{
		if (client_sockets[i] == 0)
			slot = i;
	}
	if (slot >= 0)
	{
		client_sockets[slot] = fd;
		client_ids[slot][0] = '\0';
		active_clients++;
	}
	pthread_mutex_unlock(&clients_mutex);
	return (slot);
}

/**
 * remove_client - close a connection and free its slot
 * @slot: client slot
 *
 * Return: number of clients still connected
 */
static int remove_client(int slot)
{
	int remaining;

	pthread_mutex_lock(&clients_mutex);
	close(client_sockets[slot]);
	client_sockets[slot] = 0;
	client_ids[slot][0] = '\0';
	active_clients--;
	remaining = active_clients;
	pthread_mutex_unlock(&clients_mutex);
	return (remaining);
}

/**
 * list_clients - log who is connected right now
 */
static void list_clients(void)
{
	char text[LINE_SIZE];
	size_t off = 0;
	int i, n;

	text[0] = '\0';
	pthread_mutex_lock(&clients_mutex);
	n = active_clients;
	for (i = 0; i < MAX_CLIENTS && off < sizeof(text) - 20; i++)
	{
		if (client_sockets[i] == 0)
			continue;
		off += snprintf(text + off, sizeof(text) - off, " %s",
				client_ids[i][0] ? client_ids[i] : "(login)");
	}
	pthread_mutex_unlock(&clients_mutex);
	log_msg("Connected clients (%d):%s", n, text);
}

/**
 * is_student - check an ID against the registered student list
 * @id: student ID sent by the client
 *
 * Return: 1 if registered, 0 if not
 */
static int is_student(const char *id)
{
	size_t i;

	for (i = 0; i < sizeof(students) / sizeof(students[0]); i++)
	{
		if (strcmp(students[i], id) == 0)
			return (1);
	}
	return (0);
}

/**
 * cmd_login - handle "LOGIN <id>"
 * @s: the client session
 * @arg: the student ID
 *
 * An unknown ID is rejected and the connection is closed.
 *
 * Return: 1 to end the session, 0 to continue
 */
static int cmd_login(struct session *s, const char *arg)
{
	if (s->id[0] != '\0')
	{
		send_line(s->fd, "ERR Already logged in");
		return (0);
	}
	if (!is_student(arg))
	{
		log_msg("Client %s:%d REJECTED: unknown student ID '%.15s'",
			s->ip, s->port, arg);
		send_line(s->fd, "ERR Authentication failed: unknown student ID");
		return (1);
	}
	snprintf(s->id, ID_LEN, "%s", arg);
	pthread_mutex_lock(&clients_mutex);
	snprintf(client_ids[s->slot], ID_LEN, "%s", arg);
	pthread_mutex_unlock(&clients_mutex);
	log_msg("Student %s authenticated (%s:%d)", arg, s->ip, s->port);
	send_line(s->fd, "OK Authenticated as %s", arg);
	list_clients();
	return (0);
}

/**
 * cmd_register - handle "REGISTER <event_id>"
 * @s: the client session
 * @arg: the event ID as text
 *
 * When the last place of an event is taken, every other logged-in
 * student is told with a NOTICE message.
 *
 * Return: 0 (the session always continues)
 */
static int cmd_register(struct session *s, const char *arg)
{
	int left, event;
	char notice[LINE_SIZE], *end;

	event = (int)strtol(arg, &end, 10);
	if (arg[0] == '\0' || *end != '\0')
	{
		send_line(s->fd, "ERR Invalid event ID");
		return (0);
	}
	switch (events_register(s->id, event, &left))
	{
	case REG_OK:
		log_msg("%s REGISTERED for event %d (places left: %d)",
			s->id, event, left);
		send_line(s->fd, "OK Registered for event %d. Places left: %d",
			  event, left);
		snprintf(notice, sizeof(notice),
			 "NOTICE Event %d is now full\n", event);
		if (left == 0)
			send_msg_all(notice, s->fd);
		break;
	case REG_DUPLICATE:
		log_msg("%s DUPLICATE request for event %d", s->id, event);
		send_line(s->fd, "ERR Already registered for event %d", event);
		break;
	case REG_FULL:
		log_msg("%s DENIED: event %d is full", s->id, event);
		send_line(s->fd, "ERR Event %d is full", event);
		break;
	default:
		send_line(s->fd, "ERR Event %d does not exist", event);
	}
	return (0);
}

/**
 * handle_line - run one command received from a client
 * @s: the client session
 * @line: the command line
 *
 * Only LOGIN and QUIT work before authentication. Everything else
 * is refused until the student has logged in.
 *
 * Return: 1 to end the session, 0 to continue
 */
static int handle_line(struct session *s, const char *line)
{
	char cmd[16] = "", arg[64] = "", buf[BUFFER_SIZE];

	sscanf(line, "%15s %63s", cmd, arg);
	if (strcmp(cmd, "LOGIN") == 0)
		return (cmd_login(s, arg));
	if (strcmp(cmd, "QUIT") == 0)
	{
		send_line(s->fd, "OK Goodbye %s", s->id);
		return (1);
	}
	if (s->id[0] == '\0')
	{
		send_line(s->fd, "ERR Please login first");
		return (0);
	}
	if (strcmp(cmd, "LIST") == 0)
	{
		events_format(buf, sizeof(buf));
		send_all(s->fd, buf);
	}
	else if (strcmp(cmd, "REGISTER") == 0)
		return (cmd_register(s, arg));
	else
		send_line(s->fd, "ERR Unknown command");
	return (0);
}

/**
 * end_session - log why a session ended and release the client
 * @s: the client session
 * @status: last value returned by recv_line()
 * @err: errno saved right after that call
 *
 * Registrations are committed atomically, so a client that vanishes
 * can never leave half-finished data behind. Cleanup is only the
 * client list entry and the socket.
 */
static void end_session(struct session *s, int status, int err)
{
	const char *who = s->id[0] ? s->id : "(not logged in)";
	int remaining;

	if (status == RECV_CLOSED && !running)
		log_msg("%s closed by server shutdown", who);
	else if (status == RECV_CLOSED)
		log_msg("%s disconnected (connection closed by client)", who);
	else if (status == RECV_ERROR && (err == EAGAIN || err == EWOULDBLOCK))
	{
		send_line(s->fd, "ERR Idle timeout, goodbye");
		log_msg("%s disconnected: idle timeout", who);
	}
	else if (status == RECV_ERROR)
		log_msg("%s disconnected: connection error (%s)", who,
			strerror(err));
	else if (s->id[0] == '\0')
		log_msg("%s session closed by server", who);
	else
		log_msg("%s ended the session (QUIT)", who);
	remaining = remove_client(s->slot);
	log_msg("Connected clients: %d", remaining);
}

/**
 * handle_client - the life of one client session (runs in its own thread)
 * @client_ptr: heap-allocated struct session, freed here
 *
 * Return: NULL
 */
static void *handle_client(void *client_ptr)
{
	struct session s = *(struct session *)client_ptr;
	struct timeval tv = {IDLE_TIMEOUT_SEC, 0};
	int status = 0, err = 0;
	char line[LINE_SIZE];

	free(client_ptr);	/* we keep our own copy in s */
	/* recv() fails with EAGAIN when the client is silent too long */
	setsockopt(s.fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
	send_line(s.fd, "OK Connected to University Event Registration Server");
	while (1)
	{
		status = recv_line(s.fd, line, sizeof(line));
		if (status < 0)
		{
			err = errno;
			break;
		}
		if (handle_line(&s, line))
			break;
	}
	end_session(&s, status, err);
	return (NULL);
}

/**
 * start_client - accept one connection and start its worker thread
 * @server_fd: the listening socket
 */
static void start_client(int server_fd)
{
	struct sockaddr_in address;
	socklen_t addrlen = sizeof(address);
	struct session *s;
	pthread_t thread_id;
	int fd;

	fd = accept(server_fd, (struct sockaddr *)&address, &addrlen);
	if (fd < 0)
		return;
	s = malloc(sizeof(*s));
	if (s == NULL)
	{
		close(fd);
		return;
	}
	s->fd = fd;
	s->id[0] = '\0';
	s->port = ntohs(address.sin_port);
	inet_ntop(AF_INET, &address.sin_addr, s->ip, sizeof(s->ip));
	s->slot = add_client(fd);
	if (s->slot < 0)
	{
		send_line(fd, "ERR Server is full, try again later");
		close(fd);
		free(s);
		return;
	}
	log_msg("New connection from %s:%d (slot %d)", s->ip, s->port, s->slot);
	if (pthread_create(&thread_id, NULL, handle_client, s) != 0)
	{
		remove_client(s->slot);
		free(s);
		return;
	}
	pthread_detach(thread_id);
}

/**
 * create_listener - create, bind and start a listening TCP socket
 * @port: port number
 *
 * Return: the listening socket, or -1 on error
 */
static int create_listener(int port)
{
	struct sockaddr_in address;
	int server_fd, opt = 1;

	server_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (server_fd < 0)
	{
		perror("Socket failed");
		return (-1);
	}
	/* allow immediate reuse of the port */
	setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
	memset(&address, 0, sizeof(address));
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = INADDR_ANY;
	address.sin_port = htons(port);
	if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0)
	{
		perror("Bind failed");
		close(server_fd);
		return (-1);
	}
	if (listen(server_fd, 10) < 0)
	{
		perror("Listen failed");
		close(server_fd);
		return (-1);
	}
	return (server_fd);
}

/**
 * on_signal - Ctrl+C / SIGTERM handler: ask the main loop to stop
 * @sig: signal number (unused)
 */
static void on_signal(int sig)
{
	(void)sig;
	running = 0;
}

/**
 * shutdown_clients - tell every client the server is stopping
 *
 * shutdown() makes each blocked recv() return, so every worker thread
 * finishes by itself. We then wait (at most 5 seconds) for them.
 */
static void shutdown_clients(void)
{
	int i, tries = 0, remaining;

	pthread_mutex_lock(&clients_mutex);
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		if (client_sockets[i] == 0)
			continue;
		send_line(client_sockets[i], "ERR Server shutting down");
		shutdown(client_sockets[i], SHUT_RDWR);
	}
	pthread_mutex_unlock(&clients_mutex);
	do {
		usleep(100000);
		pthread_mutex_lock(&clients_mutex);
		remaining = active_clients;
		pthread_mutex_unlock(&clients_mutex);
	} while (remaining > 0 && ++tries < 50);
}

/**
 * main - start the server
 * @argc: argument count
 * @argv: optional port number
 *
 * Return: 0 on normal shutdown, 1 on start-up error
 */
int main(int argc, char *argv[])
{
	int port = argc > 1 ? atoi(argv[1]) : PORT;
	struct sigaction sa;
	struct pollfd pfd;
	int server_fd;

	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = on_signal;
	sigaction(SIGINT, &sa, NULL);
	sigaction(SIGTERM, &sa, NULL);
	signal(SIGPIPE, SIG_IGN);
	events_load();
	server_fd = create_listener(port);
	if (server_fd < 0)
		exit(EXIT_FAILURE);
	log_msg("Multi-Threaded TCP Server listening on port %d "
		"(Ctrl+C to stop)", port);
	pfd.fd = server_fd;
	pfd.events = POLLIN;
	while (running)
	{
		/* wake up every 500 ms so we notice the stop request */
		if (poll(&pfd, 1, 500) > 0)
			start_client(server_fd);
	}
	log_msg("Shutting down...");
	close(server_fd);
	shutdown_clients();
	log_msg("Final registration counts:");
	events_summary();
	return (0);
}
