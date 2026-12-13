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
	ssize_t				n;
	struct sockaddr_in	broadcast_addr;
	struct sockaddr_in	local_addr;
	struct sockaddr_in	recv_addr;
	socklen_t			addr_len;
	struct pollfd		pfd;
	char				message[] = "DISCOVER_SERVER";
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
	pfd.revents = 0;
	poll_ret = poll(&pfd, 1, 2000);
	if (poll_ret <= 0 || (pfd.revents & POLLIN) == 0)
	{
		close(sock);
		return (NULL);
	}
	memset(&recv_addr, 0, sizeof(recv_addr));
	addr_len = sizeof(recv_addr);
	n = recvfrom(sock, recv_buf, sizeof(recv_buf) - 1, 0,
		(struct sockaddr *)&recv_addr, &addr_len);
	close(sock);
	if (n < 0)
		return (NULL);
	recv_buf[n] = '\0';
	if (inet_ntop(AF_INET, &recv_addr.sin_addr, server_ip, sizeof(server_ip)) == NULL)
		return (NULL);
	return (server_ip);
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
