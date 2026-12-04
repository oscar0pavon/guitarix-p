#ifndef GX_WINDOW_H
#define GX_WINDOW_H

#ifdef __cplusplus
extern "C" {
#endif

/* The pengine window. This is the whole interface between it and the C++ side,
 * which never includes a pengine header. */

/* Opens the window and returns once it is closed. */
void gx_window_run(void);

/* Safe to call from any thread. */
void gx_window_close(void);

#ifdef __cplusplus
}
#endif

#endif
