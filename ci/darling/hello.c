int puts(const char *);
int main(int argc, char **argv) {
    puts("Hello, world from a Mach-O built for macOS, running on nexiloopOS through Darling");
    for (int i = 1; i < argc; i++) puts(argv[i]);
    return 0;
}
