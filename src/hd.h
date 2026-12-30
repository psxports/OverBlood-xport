#ifndef OB_HD_H
#define OB_HD_H

#include "functions.h"

enum
{
    HD_ROOM,
    HD_ACTOR,
    HD_SHADOW = HD_ACTOR + 4,
    HD_EFFECT = HD_SHADOW + 4,
    HD_ITEM = HD_EFFECT + 32,
    HD_GROUPS = HD_ITEM + 2
};

void hd_logo(void);
void hd_begin_ui(void);
void hd_freeze(const GsNativeOT *table);
sint32 hd_selected(void);
void hd_fade(uint32 level);
void hd_reset(void);
void hd_release(void);
void hd_begin_scene(void);
void hd_capture(uint32 group, uint32 part, const MODEL *model);
void hd_finish_scene(void);
void hd_sprite(const GsSPRITE *sprite, const GsNativeOT *ot, uint16 priority);
void hd_fast_sprite(const GsSPRITE *sprite, const GsNativeOT *ot, uint16 priority);
void hd_box(const void *box, const GsNativeOT *ot, uint16 priority);
sint32 hd_present(float phase);

#endif
