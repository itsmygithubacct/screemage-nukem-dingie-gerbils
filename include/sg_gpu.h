#ifndef SG_GPU_H
#define SG_GPU_H

#include <stdbool.h>

struct sg_session;

/* Whether this build has the native Wayland/EGL/GLES window. */
bool sg_gpu_built(void);
/* Runs the session in a GPU window. Returns 2 when no window can be opened
 * (no Wayland session, no EGL); the caller then falls back to the terminal. */
int sg_gpu_run(struct sg_session *session);

#endif
