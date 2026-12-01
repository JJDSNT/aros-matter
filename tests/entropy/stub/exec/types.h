/* just enough of AROS to build entropy.resource's core and back-ends on Linux */
#include <stddef.h>
#include <stdint.h>
typedef unsigned char UBYTE; typedef uint32_t ULONG; typedef int32_t LONG; typedef short BOOL;
typedef void *APTR; typedef const void *CONST_APTR; typedef const char *CONST_STRPTR; typedef uintptr_t IPTR;
#define TRUE 1
#define FALSE 0
#define EIF_SOFTWARE 1
#define EIF_HARDWARE 2
