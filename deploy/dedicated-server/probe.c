/* Asks the server on this machine what a server browser asks. Exit 0 when it answers as a
 * Bridge Commander server, printing how many people are in, or ?
 * where that cannot be told; else exit 1.
 *   openbc-probe <port> */
#define _POSIX_C_SOURCE 200809L

#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    const long port = argc == 2 ? strtol(argv[1], NULL, 10) : 0;
    if (port < 1 || port > 65535) {
        fprintf(stderr, "usage: openbc-probe <port>\n");
        return 1;
    }
    const int s = socket(AF_INET, SOCK_DGRAM, 0);
    /* Asked again every half second for three: under a flood a question, or its answer,
     * can be lost on the way. */
    const struct timeval wait = { 0, 500000 };
    struct sockaddr_in to = { 0 };
    to.sin_family = AF_INET;
    to.sin_port = htons((uint16_t)port);
    to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    static const char ask[] = "\\basic\\\\info\\";
    if (s < 0 || setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof(wait)) != 0 ||
        connect(s, (struct sockaddr *)&to, sizeof(to)) != 0) {
        perror("openbc-probe");
        return 1;
    }
    char said[2048];
    ssize_t n = -1;
    for (int attempt = 0; attempt < 6 && n <= 0; attempt++) {
        if (send(s, ask, sizeof(ask) - 1, 0) != (ssize_t)(sizeof(ask) - 1)) {
            perror("openbc-probe");
            return 1;
        }
        n = recv(s, said, sizeof(said) - 1, 0);
    }
    close(s);
    said[n > 0 ? n : 0] = '\0';
    const char *people = strstr(said, "\\numplayers\\");
    if (!strstr(said, "\\gamename\\bcommander\\") || !people) {
        fprintf(stderr, "openbc-probe: no answer from a server on port %ld\n", port);
        return 1;
    }
    const long n_people = strtol(people + strlen("\\numplayers\\"), NULL, 10);
    /* Between two rounds, whoever joined and waits for the next is not counted: nobody
     * counted does not mean nobody there. */
    if (n_people == 0 && strstr(said, "\\gamemode\\debriefing")) puts("?");
    else printf("%ld\n", n_people);
    return 0;
}
