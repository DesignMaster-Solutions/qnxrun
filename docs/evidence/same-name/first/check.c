#include <stdio.h>
#include <sys/utsname.h>
int main(void) {
    struct utsname system;
    if (uname(&system) != 0) return 99;
    printf("FIRST on %s %s: exit 7\n", system.sysname, system.release);
    return 7;
}
