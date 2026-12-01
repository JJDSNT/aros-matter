/* entgo: lets the test's late source work (public port "ENTGO"), and asks once so that it seeds */
#include <exec/memory.h>
#include <exec/ports.h>
#include <proto/exec.h>
#include <proto/entropy.h>
#include <resources/entropy.h>
#include <aros/debug.h>
#include <string.h>
struct Library *EntropyBase;
int main(void){ struct MsgPort *p = AllocMem(sizeof(*p) + 8, MEMF_PUBLIC | MEMF_CLEAR); char b[16]; strcpy((char *)(p + 1), "ENTGO"); p->mp_Node.ln_Name = (char *)(p + 1); p->mp_Flags = PA_IGNORE; NEWLIST(&p->mp_MsgList); Forbid(); AddPort(p); Permit();
 EntropyBase = OpenResource(ENTROPYNAME); GetEntropy(b, 16); bug("[MARK] entgo: flags %d\n", (int)GetEntropyInfo()); return 0; }
