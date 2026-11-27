#include "common.h"

#include <errno.h>
#include <stdlib.h>
#include <sys/socket.h>

bool ConvertStringToUI64(const char *str, uint64_t *val) {
  char *end;
  errno = 0;
  unsigned long long number = strtoull(str, &end, 10);
  if (str[0] < '0' || str[0] > '9' || *end || errno == ERANGE)
    return false;

  *val = number;
  return true;
}

static uint64_t AddModulo(uint64_t a, uint64_t b, uint64_t mod) {
  if (a >= mod - b)
    return a - (mod - b);
  return a + b;
}

uint64_t MultModulo(uint64_t a, uint64_t b, uint64_t mod) {
  uint64_t result = 0;
  a %= mod;
  while (b > 0) {
    if (b % 2 == 1)
      result = AddModulo(result, a, mod);
    a = AddModulo(a, a, mod);
    b /= 2;
  }
  return result;
}

void SplitRange(uint64_t begin, uint64_t end, unsigned int parts,
                unsigned int index, uint64_t *first, uint64_t *last) {
  uint64_t size = begin <= end ? end - begin + 1 : 0;
  uint64_t length = size / parts;
  uint64_t rest = size % parts;
  uint64_t offset = length * index;
  if (index < rest) {
    offset += index;
    length++;
  } else {
    offset += rest;
  }

  if (length == 0) {
    *first = 1;
    *last = 0;
  } else {
    *first = begin + offset;
    *last = *first + (length - 1);
  }
}

int SendAll(int fd, const void *buffer, size_t size) {
  const char *data = buffer;
  size_t sent = 0;
  while (sent < size) {
    ssize_t n = send(fd, data + sent, size - sent, MSG_NOSIGNAL);
    if (n < 0 && errno == EINTR)
      continue;
    if (n < 0)
      return -1;
    if (n == 0) {
      errno = EPIPE;
      return -1;
    }
    sent += n;
  }
  return 0;
}

int ReceiveAll(int fd, void *buffer, size_t size) {
  char *data = buffer;
  size_t received = 0;
  while (received < size) {
    ssize_t n = recv(fd, data + received, size - received, 0);
    if (n < 0 && errno == EINTR)
      continue;
    if (n < 0)
      return -1;
    if (n == 0) {
      if (received == 0)
        return 0;
      errno = EPROTO;
      return -1;
    }
    received += n;
  }
  return 1;
}
