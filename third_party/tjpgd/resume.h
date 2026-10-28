#pragma once
#include "lgfx_tjpgd.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {uint32_t x,y,rst,rsc;} PocketJpegCursor;
JRESULT pocket_jd_start(lgfxJdec*,PocketJpegCursor*,uint_fast8_t);
JRESULT pocket_jd_step(lgfxJdec*,PocketJpegCursor*,uint32_t (*)(void*,void*,JRECT*));
#ifdef __cplusplus
}
#endif
