#include <aros/debug.h>
int main(int c, char **v){ bug("[MARK] %s\n", c > 1 ? v[1] : "-"); return 0; }
