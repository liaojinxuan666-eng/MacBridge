#include <stdio.h>
#include <stdlib.h>
#include <sys/utsname.h>

int main(int argc, char **argv) {
    struct utsname u;
    uname(&u);
    printf("=============================================\n");
    printf("  MacCLIDemo - Unmodified macOS ARM64 Tool\n");
    printf("=============================================\n");
    printf("Kernel:   %s %s (%s)\n", u.sysname, u.release, u.machine);
    printf("HOME:     %s\n", getenv("HOME") ? getenv("HOME") : "(unset)");
    printf("BRIDGE:   %s\n", getenv("MACBRIDGE_ACTIVE") ? "Active (Running on iOS!)" : "Native macOS");
    printf("Args (%d):", argc);
    for (int i = 0; i < argc; ++i) {
        printf(" [%d]=%s", i, argv[i]);
    }
    printf("\n");
    return 0;
}
