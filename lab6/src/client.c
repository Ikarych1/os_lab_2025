#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <arpa/inet.h>
#include <getopt.h>
#include <inttypes.h>
#include <netinet/in.h>
#include <pthread.h>
#include <sys/socket.h>

#include "common.h"

struct Server {
  struct in_addr ip;
  int port;
  uint64_t begin, end, mod;
  uint64_t answer;
  bool ok;
  pthread_t thread;
};

static bool ReadServers(FILE *file, struct Server **to, unsigned int *count) {
  char line[128];
  while (fgets(line, sizeof(line), file)) {
    size_t length = strcspn(line, "\r\n");
    if (length == sizeof(line) - 1) {
      fprintf(stderr, "Server address is too long\n");
      return false;
    }
    line[length] = '\0';
    if (!line[0] || line[0] == '#')
      continue;

    struct Server server = {0};
    char *separator = strchr(line, ':');
    uint64_t port;
    if (!separator) {
      fprintf(stderr, "Expected IPv4:port: %s\n", line);
      return false;
    }
    *separator = '\0';
    if (inet_pton(AF_INET, line, &server.ip) != 1 ||
        !ConvertStringToUI64(separator + 1, &port) ||
        port < 1 || port > 65535) {
      fprintf(stderr, "Invalid server: %s:%s\n", line, separator + 1);
      return false;
    }
    server.port = (int)port;

    struct Server *next = realloc(*to, ((size_t)*count + 1) * sizeof(server));
    if (!next) {
      perror("realloc");
      return false;
    }
    *to = next;
    (*to)[*count] = server;
    ++*count;
  }
  if (ferror(file)) {
    perror("read servers");
    return false;
  }
  if (*count == 0) {
    fprintf(stderr, "No servers in the file\n");
    return false;
  }
  return true;
}

static void *Request(void *argument) {
  struct Server *to = argument;
  struct sockaddr_in server = {0};
  server.sin_family = AF_INET;
  server.sin_port = htons(to->port);
  server.sin_addr = to->ip;

  int sck = socket(AF_INET, SOCK_STREAM, 0);
  if (sck < 0) {
    perror("socket");
    return NULL;
  }

  uint64_t task[3] = {to->begin, to->end, to->mod};
  if (connect(sck, (struct sockaddr *)&server, sizeof(server)) < 0) {
    perror("connect");
  } else if (SendAll(sck, task, sizeof(task)) < 0) {
    perror("send");
  } else if (ReceiveAll(sck, &to->answer, sizeof(to->answer)) != 1 ||
             to->answer >= to->mod) {
    fprintf(stderr, "Invalid or missing reply from port %d\n", to->port);
  } else {
    to->ok = true;
  }

  close(sck);
  return NULL;
}

int main(int argc, char **argv) {
  uint64_t k = 0;
  uint64_t mod = 0;
  bool have_k = false;
  const char *servers = NULL;

  while (true) {
    static struct option options[] = {{"k", required_argument, 0, 0},
                                      {"mod", required_argument, 0, 0},
                                      {"servers", required_argument, 0, 0},
                                      {0, 0, 0, 0}};

    int option_index = 0;
    int c = getopt_long(argc, argv, "", options, &option_index);

    if (c == -1)
      break;

    if (c != 0)
      return 1;
    switch (option_index) {
    case 0:
      if (!ConvertStringToUI64(optarg, &k)) {
        fprintf(stderr, "Invalid k\n");
        return 1;
      }
      have_k = true;
      break;
    case 1:
      if (!ConvertStringToUI64(optarg, &mod) || mod == 0) {
        fprintf(stderr, "Invalid mod\n");
        return 1;
      }
      break;
    case 2:
      servers = optarg;
      break;
    }
  }

  if (!have_k || mod == 0 || !servers || optind != argc) {
    fprintf(stderr, "Using: %s --k 1000 --mod 5 --servers /path/to/file\n",
            argv[0]);
    return 1;
  }

  FILE *file = fopen(servers, "r");
  if (!file) {
    perror(servers);
    return 1;
  }
  unsigned int servers_num = 0;
  struct Server *to = NULL;
  bool ok = ReadServers(file, &to, &servers_num);
  fclose(file);
  if (!ok) {
    free(to);
    return 1;
  }

  unsigned int started = 0;
  for (; started < servers_num; started++) {
    struct Server *server = &to[started];
    SplitRange(1, k, servers_num, started, &server->begin, &server->end);
    server->mod = mod;
    int err = pthread_create(&server->thread, NULL, Request, server);
    if (err != 0) {
      fprintf(stderr, "pthread_create: %s\n", strerror(err));
      break;
    }
  }

  uint64_t answer = 1 % mod;
  ok = started == servers_num;
  for (unsigned int i = 0; i < started; i++) {
    pthread_join(to[i].thread, NULL);
    if (to[i].ok)
      answer = MultModulo(answer, to[i].answer, mod);
    else
      ok = false;
  }
  free(to);

  if (!ok)
    return 1;
  printf("Result: %" PRIu64 "\n", answer);
  return 0;
}
