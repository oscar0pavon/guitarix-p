#ifndef GX_WINDOW_H
#define GX_WINDOW_H

#include <stdbool.h>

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
  GX_KNOB_OUTPUT,
  //of the High Gain engine
  GX_KNOB_LOW,
  GX_KNOB_HG_MID,
  GX_KNOB_HIGH,
  GX_KNOB_POST,
  GX_KNOB_RESONANCE,
  GX_KNOB_HG_PRESENCE,
  //of the Rectifier engine
  GX_KNOB_RECT_BASS,
  GX_KNOB_RECT_MID,
  GX_KNOB_RECT_TREBLE,
  GX_KNOB_RECT_MASTER,
  GX_KNOB_RECT_PRESENCE,
  //of the Triple Lead engine
  GX_KNOB_TRI_BASS,
  GX_KNOB_TRI_MID,
  GX_KNOB_TRI_TREBLE,
  GX_KNOB_TRI_MASTER,
  GX_KNOB_TRI_PRESENCE,
  GX_KNOB_TRI_RESONANCE,
  //of the pedals
  GX_KNOB_OD_DRIVE,
  GX_KNOB_OD_LEVEL,
  GX_KNOB_OD_TONE,
  GX_KNOB_DIST_DRIVE,
  GX_KNOB_DIST_LEVEL,
  GX_KNOB_DIST_HIGH,
  GX_KNOB_DELAY_TEMPO,
  GX_KNOB_DELAY_REPEATS,
  GX_KNOB_DELAY_LEVEL,
  GX_KNOB_REVERB_ROOM,
  GX_KNOB_REVERB_MIX,
  GX_KNOB_REVERB_DAMP,
  GX_KNOB_COMP_THRESHOLD,
  GX_KNOB_COMP_RATIO,
  GX_KNOB_COMP_ATTACK,
  GX_KNOB_BOOST,
  GX_KNOB_CHORUS_LEVEL,
  GX_KNOB_CHORUS_RATE,
  GX_KNOB_CHORUS_MIX,
  GX_KNOB_TREMOLO_RATE,
  GX_KNOB_TREMOLO_DEPTH,
  GX_KNOB_TREMOLO_MIX,
  //of the top bar
  GX_KNOB_INPUT,
  GX_KNOB_GATE,
  GX_KNOB_LEVEL,
  GX_KNOB_COUNT
};

//the amps, in the order of amp_designs
enum { GX_AMP_COUNT = 9 };
enum GxMeter { GX_METER_INPUT, GX_METER_OUTPUT, GX_METERS };
enum GxLevel { GX_LEVEL_NORMAL, GX_LEVEL_HIGH, GX_LEVEL_CLIPPED };

//the kinds of pedal, each on the board once at most
enum { GX_PEDALS = 8 };

//the floating panels
enum GxPanel { GX_PANEL_AMP, GX_PANEL_CAB, GX_PANELS };

//a custom choice of a panel, shown as its text. step is -1 or 1 on request
typedef struct GxOption {
  int id;
  enum GxPanel panel;
  //opens something and has no other value to step to
  bool opens;
  char text[64];
} GxOption;

enum { GX_OPTIONS_MAX = 12 };
enum { GX_FILES_MAX = 512, GX_FILE_BYTES = 256 };
//each starts with the cabinet's own
enum { GX_CAB_COLORS = 7, GX_CAB_COVERINGS = 5, GX_CAB_CLOTHS = 5 };

//the built-in cabinets, in the order of cabinet_models
enum { GX_CAB_COUNT = 12 };

/* What the window asks of its host. All are called from a thread of the
 * window. position runs from 0 to 1. */
typedef struct GxWindowHost {
  void *context;
  void (*turn)(void *context, enum GxKnobName knob, float position);
  void (*reset)(void *context, enum GxKnobName knob);
  void (*select)(void *context, int amp);
  void (*select_cab)(void *context, int cab);
  void (*load_rig)(void *context, const char *name);
  //under a new name, or over the rig of that name
  void (*save_rig)(void *context, const char *name);
  //the module of a knob, on or off
  void (*toggle)(void *context, enum GxKnobName knob);
  void (*mute)(void *context);
  void (*choose)(void *context, int option, int step);
  //a name of the shown files, ".." for the folder above
  void (*pick)(void *context, const char *name);
  //the switches on the faceplate
  void (*power)(void *context);
  void (*bright)(void *context);
  //the pedals of the board from left to right
  void (*arrange)(void *context, const int *pedals, int count);
} GxWindowHost;

//whether there is a Wayland display with a seat. pengine crashes or hangs
//without them
bool gx_window_available(void);

/* Opens the window and returns once it is closed. art_directory holds the
 * exported models. */
bool gx_window_run(const char *art_directory, GxWindowHost host);

/* All are safe to call from any thread. value is what a turned knob reads, and a
 * disabled one is drawn dimmed. */
void gx_window_show_knob(enum GxKnobName knob, float position, float value);
void gx_window_enable_knob(enum GxKnobName knob, bool enabled);
void gx_window_show_amp(int amp);
//-1 for none of the built-in ones
void gx_window_show_cab(int cab);
//the saved rigs, and which one is loaded, or -1
void gx_window_show_rigs(const char *const *names, int count, int current);
//filled runs from 0 to 1
void gx_window_show_meter(enum GxMeter meter, float filled, enum GxLevel level);
void gx_window_show_mute(bool muted);
//the choices of both panels, and a warning, empty for none
void gx_window_show_options(const GxOption *options, int count,
                            const char *warning);
//bright is -1 for an amp without that switch
//opens the file list, a folder's name ending in "/". a NULL title closes it
void gx_window_show_files(const char *title, const char *const *names,
                          int count);
//0 is the cabinet's own of each
void gx_window_show_cab_finish(int color, int covering, int cloth);
void gx_window_show_switches(bool powered, int bright);
//the pedals of the board from left to right
void gx_window_show_board(const int *pedals, int count);
void gx_window_close(void);

#ifdef __cplusplus
}
#endif

#endif
