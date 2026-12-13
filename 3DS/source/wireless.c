#include "wireless.h"
#include "protocol.h"

// globals
int					socket_fd;
struct sockaddr_in	server_addr;

int	open_socket(int port)
{
	int		sock;
	struct sockaddr_in	local_addr;

	sock = socket(AF_INET, SOCK_DGRAM, 0);
	if (sock < 0)
		return (-1);
	memset(&local_addr, 0, sizeof(local_addr));
	local_addr.sin_family = AF_INET;
	local_addr.sin_port = htons(port);
	local_addr.sin_addr.s_addr = htonl(INADDR_ANY);
	if (bind(sock, (struct sockaddr *)&local_addr, sizeof(local_addr)) < 0)
	{
		close(sock);
		return (-1);
	}
	return (sock);
}

char *discover_server_ip(void)
{
	static char			server_ip[INET_ADDRSTRLEN];
	int					sock;
	int					broadcast = 1;
	int					poll_ret;
	int					remaining;
	ssize_t				n;
	u64					start_time;
	u64					elapsed;
	struct sockaddr_in	broadcast_addr;
	struct sockaddr_in	local_addr;
	struct sockaddr_in	recv_addr;
	socklen_t			addr_len;
	struct pollfd		pfd;
	char				message[] = "DISCOVER_SERVER";
	static const char	response[] = "Sinal recebido!";
	char				recv_buf[64];

	sock = socket(AF_INET, SOCK_DGRAM, 0);
	if (sock < 0)
		return (NULL);
	if (setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &broadcast, sizeof(broadcast)) < 0)
	{
		close(sock);
		return (NULL);
	}
	memset(&local_addr, 0, sizeof(local_addr));
	local_addr.sin_family = AF_INET;
	local_addr.sin_port = htons(PORT);
	local_addr.sin_addr.s_addr = htonl(INADDR_ANY);
	if (bind(sock, (struct sockaddr *)&local_addr, sizeof(local_addr)) < 0)
	{
		close(sock);
		return (NULL);
	}
	memset(&broadcast_addr, 0, sizeof(broadcast_addr));
	broadcast_addr.sin_family = AF_INET;
	broadcast_addr.sin_port = htons(PORT);
	broadcast_addr.sin_addr.s_addr = htonl(INADDR_BROADCAST);
	if (sendto(sock, message, sizeof(message) - 1, 0,
		(struct sockaddr *)&broadcast_addr, sizeof(broadcast_addr)) < 0)
	{
		close(sock);
		return (NULL);
	}
	pfd.fd = sock;
	pfd.events = POLLIN;
	start_time = osGetTime();
	while (1)
	{
		elapsed = osGetTime() - start_time;
		if (elapsed >= 2000)
			break ;
		remaining = 2000 - (int)elapsed;
		pfd.revents = 0;
		poll_ret = poll(&pfd, 1, remaining);
		if (poll_ret < 0)
		{
			if (errno == EINTR)
				continue ;
			break ;
		}
		if (poll_ret == 0)
			break ;
		if ((pfd.revents & POLLIN) == 0)
			continue ;
		memset(&recv_addr, 0, sizeof(recv_addr));
		addr_len = sizeof(recv_addr);
		n = recvfrom(sock, recv_buf, sizeof(recv_buf), 0,
			(struct sockaddr *)&recv_addr, &addr_len);
		if (n < 0)
		{
			if (errno == EINTR)
				continue ;
			break ;
		}
		if (n != (ssize_t)(sizeof(response) - 1)
			|| memcmp(recv_buf, response, sizeof(response) - 1) != 0)
			continue ;
		if (inet_ntop(AF_INET, &recv_addr.sin_addr, server_ip, sizeof(server_ip)) != NULL)
		{
			close(sock);
			return (server_ip);
		}
		break ;
	}
	close(sock);
	return (NULL);
}

void	send_input(int socket_fd, char *server_ip, packet packet_input)
{
	struct sockaddr_in	server_addr;

	memset(&server_addr, 0, sizeof(server_addr));
	server_addr.sin_family = AF_INET;
	server_addr.sin_port = htons(PORT);
	if (inet_pton(AF_INET, server_ip, &server_addr.sin_addr) != 1)
		return ;
	sendto(
		socket_fd,
		&packet_input,
		sizeof(packet),
		0,
		(struct sockaddr *)&server_addr,
		sizeof(server_addr)
	);
}
