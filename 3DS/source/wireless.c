#include "wireless.h"
#include "protocol.h"

// globals
int					socket_fd;
struct sockaddr_in	server_addr;

int	open_socket(int port)
{
	int			sock;
	struct sockaddr_in	local_addr;

	sock = socket(AF_INET, SOCK_DGRAM, 0);
	if (sock < 0)
		return (-1);

	/*
	 * On Nintendo 3DS, libctru defines SO_BROADCAST as 0 and documents
	 * it as unrequired for compatibility. Do not pass this placeholder
	 * option to setsockopt(): SOC may reject it with EINVAL.
	 * UDP broadcast does not require this option on the 3DS.
	 */
	memset(&local_addr, 0, sizeof(local_addr));
	local_addr.sin_family = AF_INET;
	local_addr.sin_port = htons(port);
	local_addr.sin_addr.s_addr = htonl(INADDR_ANY);
	if (bind(sock, (struct sockaddr *)&local_addr, sizeof(local_addr)) < 0)
	{
		int saved_errno = errno;
		close(sock);
		errno = saved_errno;
		return (-1);
	}
	return (sock);
}
char *discover_server_ip(int sock, char *server_info, size_t info_size)
{
	static char			server_ip[INET_ADDRSTRLEN];
	int					poll_ret;
	int					remaining;
	ssize_t				n;
	u64					start_time;
	u64					elapsed;
	struct sockaddr_in	broadcast_addr;
	struct sockaddr_in	recv_addr;
	socklen_t			addr_len;
	struct pollfd		pfd;
	char				message[] = "DISCOVER_SERVER";
	static const char	response[] = "Sinal recebido!";
	char				recv_buf[128];
	size_t				prefix_size = sizeof(response) - 1;

	if (server_info != NULL && info_size > 0)
		snprintf(server_info, info_size, "DISCOVERY: NO REPLY");
	if (sock < 0)
		return (NULL);
	memset(&broadcast_addr, 0, sizeof(broadcast_addr));
	broadcast_addr.sin_family = AF_INET;
	broadcast_addr.sin_port = htons(PORT);
	broadcast_addr.sin_addr.s_addr = htonl(INADDR_BROADCAST);
	if (sendto(sock, message, sizeof(message) - 1, 0,
		(struct sockaddr *)&broadcast_addr, sizeof(broadcast_addr)) < 0)
	{
		if (server_info != NULL && info_size > 0)
			snprintf(server_info, info_size, "DISCOVERY SEND ERR %d", errno);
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
		n = recvfrom(sock, recv_buf, sizeof(recv_buf) - 1, 0,
			(struct sockaddr *)&recv_addr, &addr_len);
		if (n < 0)
		{
			if (errno == EINTR)
				continue ;
			break ;
		}
		recv_buf[n] = '\0';
		if (n < (ssize_t)prefix_size
			|| memcmp(recv_buf, response, prefix_size) != 0)
			continue ;
		if (server_info != NULL && info_size > 0)
		{
			if (n > (ssize_t)prefix_size)
				snprintf(server_info, info_size, "%s", recv_buf + prefix_size);
			else
				snprintf(server_info, info_size, "LEGACY SWITCH REPLY");
		}
		if (inet_ntop(AF_INET, &recv_addr.sin_addr, server_ip, sizeof(server_ip)) != NULL)
			return (server_ip);
		break ;
	}
	if (server_info != NULL && info_size > 0
		&& strcmp(server_info, "DISCOVERY: NO REPLY") == 0)
		snprintf(server_info, info_size, "DISCOVERY TIMEOUT");
	return (NULL);
}

ssize_t	send_input(int socket_fd, char *server_ip, packet packet_input)
{
	struct sockaddr_in	server_addr;

	memset(&server_addr, 0, sizeof(server_addr));
	server_addr.sin_family = AF_INET;
	server_addr.sin_port = htons(PORT);
	if (inet_pton(AF_INET, server_ip, &server_addr.sin_addr) != 1)
	{
		errno = EINVAL;
		return (-1);
	}
	return (sendto(
		socket_fd,
		&packet_input,
		sizeof(packet),
		0,
		(struct sockaddr *)&server_addr,
		sizeof(server_addr)
	));
}


ssize_t send_input_v2(int socket_fd, char *server_ip, packet_v2 packet_input)
{
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    if (inet_pton(AF_INET, server_ip, &server_addr.sin_addr) != 1)
    {
        errno = EINVAL;
        return -1;
    }
    return sendto(socket_fd, &packet_input, sizeof(packet_v2), 0,
        (struct sockaddr *)&server_addr, sizeof(server_addr));
}
