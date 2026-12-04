/* Host audition only: preserve binary PCM on Windows without editing the fixture. */
#include <stdio.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
int xeno_fixture_main(int argc, char **argv);
int main(int argc, char **argv) {
#ifdef _WIN32
    if (_setmode(_fileno(stdout), _O_BINARY) == -1) {
        perror("binary stdout");
        return 1;
    }
#endif
    return xeno_fixture_main(argc, argv);
}
