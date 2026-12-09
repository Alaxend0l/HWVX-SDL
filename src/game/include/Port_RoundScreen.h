/* The offline battle's round screen: the 16-car round's players in pages of
 * four, the way the online summary shows players 5-8 (Port_Online.c).
 * Port-only file; see Port_RoundScreen.c. */
#ifndef PORT_ROUNDSCREEN_H
#define PORT_ROUNDSCREEN_H

#include "common.h"

int Port_RoundScreenPaging(const void *header);   /* the screen is up with players past 4 */
int Port_RoundScreenRead(const void *header, u32 id, u32 arg, s32 *out);   /* a var for the port in the row, this page */

#endif
