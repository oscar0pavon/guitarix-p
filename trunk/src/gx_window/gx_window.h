#ifndef GX_WINDOW_H
#define GX_WINDOW_H

#ifdef __cplusplus
extern "C" {
#endif

/* The pengine window. This is the whole interface between it and the C++ side,
 * which never includes a pengine header. */

enum GxKnobName {
  GX_KNOB_GAIN,
  GX_KNOB_BASS,
  GX_KNOB_MID,
  GX_KNOB_TREBLE,
  GX_KNOB_MASTER,
  GX_KNOB_PRESENCE,
  GX_KNOB_DEPTH,
  GX_KNOB_COUNT
};

/* What the window asks of its host. Both are called from a thread of the
 * window. position runs from 0 to 1. */
typedef struct GxWindowHost {
  void *context;
  void (*turn)(void *context, enum GxKnobName knob, float position);
  void (*reset)(void *context, enum GxKnobName knob);
} GxWindowHost;

/* Opens the window and returns once it is closed. art_directory holds the
 * exported models. */
void gx_window_run(const char *art_directory, GxWindowHost host);

/* Both are safe to call from any thread. */
void gx_window_show_knob(enum GxKnobName knob, float position);
void gx_window_close(void);

#ifdef __cplusplus
}
#endif

#endif
