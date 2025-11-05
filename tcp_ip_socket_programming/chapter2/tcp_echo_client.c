#include <arpa/inet.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define RCVBUF_SIZE 32

void die_with_error(char *error_message);

int main(int argc, char *argv[]) {
  int sock;
  struct sockaddr_in echo_serv_addr;
  unsigned short echo_serv_port;
  char *serv_ip;
  char *echo_string;
  char echo_buffer[RCVBUF_SIZE];
  unsigned int echo_string_len;
  int bytes_rcvd, total_bytes_rcvd;

  if ((argc < 3) || (argc > 4)) {
    fprintf(stderr, "Usage: %s <Server IP> <Echo Word> [<Echo Port>]\n",
            argv[0]);
    exit(1);
  }

  serv_ip = argv[1];
  echo_string = argv[2];

  if (argc == 4) {
    echo_serv_port = atoi(argv[3]);
  } else {
    echo_serv_port = 7;
  }

  if ((sock = socket(PF_INET, SOCK_STREAM, IPPROTO_TCP)) < 0) {
    die_with_error("socket() failed");
  }

  memset(&echo_serv_addr, 0, sizeof(echo_serv_addr));
  echo_serv_addr.sin_family = AF_INET;
  echo_serv_addr.sin_addr.s_addr = inet_addr(serv_ip);
  echo_serv_addr.sin_port = htons(echo_serv_port);

  if (connect(sock, (struct sockaddr *)&echo_serv_addr,
              sizeof(echo_serv_addr)) < 0) {
    die_with_error("connect() failed");
  }

  echo_string_len = strlen(echo_string);

  if (send(sock, echo_string, echo_string_len, 0) != echo_string_len) {
    die_with_error("send() sent a different number of bytes than expected");
  }

  total_bytes_rcvd = 0;
  printf("Received: ");
  while (total_bytes_rcvd < echo_string_len) {
    if ((bytes_rcvd = recv(sock, echo_buffer, RCVBUF_SIZE - 1, 0)) < 0) {
      die_with_error("recv() failed or connection closed permanently");
    }
    total_bytes_rcvd += bytes_rcvd;
    echo_buffer[bytes_rcvd] = '\0';
    printf(echo_buffer);
  }

  printf("\n");
  close(sock);
  exit(0);
}
