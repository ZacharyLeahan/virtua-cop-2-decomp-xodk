/* Coverage probe sink (see SYS_COV in sys.h). */
#include "sys.h"

void sys_cov_hit(const char *fn)
{
    re_log("COV %s tick %u", fn, (unsigned)g_reTick);
}
