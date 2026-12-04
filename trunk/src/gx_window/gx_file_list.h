#ifndef GX_FILE_LIST_H
#define GX_FILE_LIST_H

#include <stdbool.h>

#include "gx_window.h"

/* A floating list of a folder's files, filled by the host through
 * gx_window_show_files(). Scroll it with the wheel. */

bool gx_file_list_open(void);

/* Call between pe_text_begin() and pe_text_end(), after what it may cover. */
void gx_file_list_draw(void);

/* These return whether the list took the event. */
bool gx_file_list_click(const GxWindowHost *host, float x, float y);
bool gx_file_list_scroll(int notches);

#endif
