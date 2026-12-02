#include "sg_gpu.h"

bool sg_gpu_built(void)
{
    return false;
}

int sg_gpu_run(struct sg_session *session)
{
    (void)session;
    return 2;
}
