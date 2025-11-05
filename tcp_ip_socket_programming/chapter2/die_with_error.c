#include <stdio.h>
#include <stdlib.h>

void die_with_error(char *error_message) {
  perror(error_message);
  exit(1);
}
