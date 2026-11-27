#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <errno.h>
#include <getopt.h>
#include <inttypes.h>
#include <netinet/in.h>
#include <pthread.h>
#include <sys/socket.h>

#include "common.h"

struct FactorialArgs {
  uint64_t begin;
  uint64_t end;
  uint64_t mod;
  uint64_t result;
};

static uint64_t Factorial(const struct FactorialArgs *args) {
  uint64_t ans = 1 % args->mod;
  if (args->begin <= args->mod && args->mod <= args->end)
    return 0;
  for (uint64_t i = args->begin; i <= args->end; i++) {
    ans = MultModulo(ans, i, args->mod);
    if (i == args->end || ans == 0)
      break;
  }
  return ans;
}

static void *ThreadFactorial(void *args) {
  struct FactorialArgs *fargs = args;
  fargs->result = Factorial(fargs);
  return NULL;
}

int main(int argc, char **argv) {
  unsigned int tnum = 0;
  int port = 0;

  while (true) {
    static struct option options[] = {{"port", required_argument, 0, 0},
                                      {"tnum", required_argument, 0, 0},
                                      {0, 0, 0, 0}};

    int option_index = 0;
    int c = getopt_long(argc, argv, "", options, &option_index);

    if (c == -1)
      break;

    if (c != 0)
      return 1;
    uint64_t value;
    if (!ConvertStringToUI64(optarg, &value) || value == 0) {
      fprintf(stderr, "Invalid number: %s\n", optarg);
      return 1;
    }

    switch (option_index) {
    case 0:
      if (value > 65535) {
        fprintf(stderr, "Invalid port\n");
        return 1;
      }
      port = (int)value;
      break;
    case 1:
      if (value > UINT_MAX) {
        fprintf(stderr, "Invalid tnum\n");
        return 1;
      }
      tnum = (unsigned int)value;
      break;
    }
  }

  if (port == 0 || tnum == 0 || optind != argc) {
    fprintf(stderr, "Using: %s --port 20001 --tnum 4\n", argv[0]);
    return 1;
  }

  int server_fd = socket(AF_INET, SOCK_STREAM, 0);
  if (server_fd < 0) {
    perror("socket");
    return 1;
  }

  struct sockaddr_in server = {0};
  server.sin_family = AF_INET;
  server.sin_port = htons((uint16_t)port);
  server.sin_addr.s_addr = htonl(INADDR_ANY);

  int opt_val = 1;
  if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt_val, sizeof(opt_val)) < 0) {
    perror("setsockopt");
    close(server_fd);
    return 1;
  }

  int err = bind(server_fd, (struct sockaddr *)&server, sizeof(server));
  if (err < 0) {
    perror("bind");
    close(server_fd);
    return 1;
  }

  err = listen(server_fd, 128);
  if (err < 0) {
    perror("listen");
    close(server_fd);
    return 1;
  }

  pthread_t *threads = calloc(tnum, sizeof(*threads));
  struct FactorialArgs *args = calloc(tnum, sizeof(*args));
  if (!threads || !args) {
    perror("calloc");
    free(threads);
    free(args);
    close(server_fd);
    return 1;
  }

  printf("Server listening at %d\n", port);
  while (true) {
    struct sockaddr_in client;
    socklen_t client_len = sizeof(client);
    int client_fd = accept(server_fd, (struct sockaddr *)&client, &client_len);

    if (client_fd < 0) {
      if (errno == EINTR)
        continue;
      perror("accept");
      break;
    }

    while (true) {
      uint64_t from_client[3];
      int read = ReceiveAll(client_fd, from_client, sizeof(from_client));

      if (!read)
        break;
      if (read < 0) {
        perror("recv");
        break;
      }

      uint64_t begin = from_client[0];
      uint64_t end = from_client[1];
      uint64_t mod = from_client[2];
      if (begin == 0 || mod == 0) {
        fprintf(stderr, "Invalid task\n");
        break;
      }

      printf("Receive: %" PRIu64 " %" PRIu64 " %" PRIu64 "\n", begin, end, mod);

      unsigned int started = 0;
      for (; started < tnum; started++) {
        SplitRange(begin, end, tnum, started,
                   &args[started].begin, &args[started].end);
        args[started].mod = mod;
        err = pthread_create(&threads[started], NULL, ThreadFactorial,
                             &args[started]);
        if (err != 0) {
          fprintf(stderr, "pthread_create: %s\n", strerror(err));
          break;
        }
      }

      uint64_t total = 1 % mod;
      for (unsigned int i = 0; i < started; i++) {
        pthread_join(threads[i], NULL);
        total = MultModulo(total, args[i].result, mod);
      }
      if (started != tnum)
        break;

      printf("Total: %" PRIu64 "\n", total);

      if (SendAll(client_fd, &total, sizeof(total)) < 0) {
        perror("send");
        break;
      }
    }

    shutdown(client_fd, SHUT_RDWR);
    close(client_fd);
  }

  free(threads);
  free(args);
  close(server_fd);
  return 1;
}
