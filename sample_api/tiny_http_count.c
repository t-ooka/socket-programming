#include <stddef.h>
#define _POSIX_C_SOURCE 200112L
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#define RECV_BUF_SIZE 4096

static bool send_all(int fd, const char *buf, size_t len) {
  size_t sent = 0;
  while (sent < len) {
    ssize_t n = send(fd, buf + sent, len - sent, 0);
    if (n < 0) {
      if (errno == EINTR)
        continue;
      return false;
    }
    if (n == 0)
      return false;
    sent += (ssize_t)n;
  }
  return true;
}

static void send_http(int fd, int status, const char *reason,
                      const char *body_text) {
  char header[512];
  size_t body_len = body_text ? strlen(body_text) : 0;
  int n = snprintf(header, sizeof(header),
                   "HTTP/1.1 %d %s\r\n"
                   "Content-Type: text/plain; charset=utf-8\r\n"
                   "Content-Length: %zu\r\n"
                   "Connection: close\r\n"
                   "\r\n",
                   status, reason, body_len);
  if (n < 0 || (size_t)n >= sizeof(header))
    return;
  send_all(fd, header, (size_t)n);
  if (body_len > 0)
    send_all(fd, body_text, body_len);
}

static bool parse_two_longs(const char *s, long *a, long *b) {
  const char *comma = strchr(s, ',');
  if (!comma)
    return false;

  char *endp = NULL;
  errno = 0;
  long left = strtol(s, &endp, 10);
  if (errno != 0 || endp != comma)
    return false;

  const char *right_str = comma + 1;
  char *endp2 = NULL;
  errno = 0;
  long right = strtol(right_str, &endp2, 10);
  if (errno != 0 || *endp2 != '\0')
    return false;

  *a = left;
  *b = right;
  return true;
}

static void handle_client(int cfd) {
  char buf[RECV_BUF_SIZE + 1];
  ssize_t n = recv(cfd, buf, RECV_BUF_SIZE, 0);
  if (n <= 0) {
    send_http(cfd, 400, "Bad Request", "bad request\n");
    return;
  }
  buf[n] = '\0';

  char method[16], target[2048], version[16];
  if (sscanf(buf, "%15s %2047s %15s", method, target, version) != 3) {
    send_http(cfd, 400, "Bad Request", "bad request\n");
    return;
  }

  if (strcmp(method, "GET") != 0) {
    send_http(cfd, 405, "Method Not Allowed", "only GET is allowed\n");
    return;
  }

  if (strncmp(version, "HTTP/1.1", 8) != 0) {
    send_http(cfd, 400, "Bad Request", "require HTTP/1.1\n");
    return;
  }

  const char *prefix = "/count?=";
  if (strncmp(target, prefix, strlen(prefix)) != 0) {
    send_http(cfd, 404, "Not Found", "not found\n");
    return;
  }

  const char *query = target + (int)strlen(prefix); // "X,Y"
  long a, b;
  if (!parse_two_longs(query, &a, &b)) {
    send_http(cfd, 400, "Bad Request", "query must be like /count?=1,2\n");
    return;
  }

  long sum = a + b;

  char body[64];
  snprintf(body, sizeof(body), "%ld\n", sum);
  send_http(cfd, 200, "OK", body);
}

int main(int argc, char **argv) {
  int port = 8080;
  if (argc >= 2) {
    port = atoi(argv[1]);
    if (port <= 0 || port > 65535) {
      fprintf(stderr, "Invalid port: %s\n", argv[1]);
      return 1;
    }
  }

  int sfd = socket(AF_INET, SOCK_STREAM, 0);
  if (sfd < 0) {
    perror("socket");
    return 1;
  }

  int yes = 1;
  if (setsockopt(sfd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) < 0) {
    perror("setsockopt");
    close(sfd);
    return 1;
  }

  struct sockaddr_in addr;
  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_ANY); // 0.0.0.0 で待ち受け
  addr.sin_port = htons((uint16_t)port);

  if (bind(sfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
    perror("bind");
    close(sfd);
    return 1;
  }

  if (listen(sfd, 16) < 0) {
    perror("listen");
    close(sfd);
    return 1;
  }

  printf("listening on port %d ... (Ctrl-C to stop)\n", port);

  for (;;) {
    struct sockaddr_in cli;
    socklen_t clilen = sizeof(cli);
    int cfd = accept(sfd, (struct sockaddr *)&cli, &clilen);
    if (cfd < 0) {
      if (errno == EINTR)
        continue;
      perror("accept");
      break;
    }
    handle_client(cfd);
    close(cfd);
  }

  close(sfd);
  return 0;
}
