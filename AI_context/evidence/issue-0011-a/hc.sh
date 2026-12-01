# hc.sh SRCROOT OUT: mix test for the host's gcc, AROS types stubbed (logic only; run in AROS for the record)
d=$(mktemp -d); mkdir -p $d/exec $d/resources $d/CUnit
echo 'typedef unsigned char UBYTE; typedef unsigned int ULONG; typedef short BOOL; typedef void *APTR; typedef int LONG; 
#define TRUE 1
#define FALSE 0' > $d/exec/types.h
echo 'struct Library{int x;};' > $d/exec/libraries.h; echo 'struct SignalSemaphore{int x;};' > $d/exec/semaphores.h; : > $d/resources/entropy.h
cat > $d/CUnit/Basic.h <<'X'
#include <stdio.h>
static int bad; typedef int*CU_pSuite; static int dummy;
#define CU_ASSERT(x) do{ if(!(x)) bad=1; }while(0)
#define CUE_SUCCESS 0
#define CU_initialize_registry() 0
#define CU_get_error() 0
#define CU_add_suite(a,b,c) (&dummy)
#define CU_add_test(p,n,f) (bad=0,f(),printf("%s: %s\n",n,bad?"FAILED":"passed"),1)
#define CU_cleanup_registry()
#define CU_basic_set_mode(x)
#define CU_basic_run_tests()
#define CU_automated_package_name_set(x)
#define CU_set_output_filename(x)
#define CU_automated_enable_junit_xml(x)
#define CU_automated_run_tests()
X
: > $d/CUnit/Automated.h
gcc -w -O2 -I$d -I$1/rom/entropy -o $2 $1/developer/debug/test/entropy/cunit-entropy-mix.c && $2
