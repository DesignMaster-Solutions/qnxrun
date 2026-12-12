#include <stdio.h>
#include <sys/utsname.h>
int main(void) {
    struct utsname system;
    if (uname(&system) != 0) return 99;
    printf("SECOND on %s %s: exit 0\n", system.sysname, system.release);
    return 0;
}
