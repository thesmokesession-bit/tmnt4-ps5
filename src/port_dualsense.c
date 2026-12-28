/* Adaptive-trigger support.  The PS5 payload SDK has no public pad header, so
 * the two entry points and the 120-byte trigger-effect parameter are declared
 * here from the public reverse-engineered PS5 pad ABI.  No input is read from
 * these handles; SDL keeps doing that. */
#include "port_dualsense.h"

#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>

int sceUserServiceGetInitialUser(int32_t *user_id);
int sceUserServiceGetForegroundUser(int32_t *user_id);
int sceUserServiceGetLoginUserIdList(int32_t *user_ids);
int sceUserServiceInitialize(const void *params);
int scePadInit(void);
int scePadGetHandle(int32_t user_id, int32_t port_type, int32_t index);
int scePadOpen(int32_t user_id, int32_t port_type, int32_t index, const void *params);
int scePadSetTriggerEffect(int32_t handle, const void *param);

#define MAX_HANDLES 8

/* Layout of ScePadTriggerEffectParam (public reverse-engineered ABI):
 * trigger mask, 7 pad bytes, then two 56-byte commands, one for L2 and one
 * for R2.  Each command is a 32-bit mode, 4 pad bytes and 48 data bytes. */
typedef struct {
  uint8_t trigger_mask;
  uint8_t padding[7];
  struct {
    int32_t mode;
    uint8_t padding[4];
    uint8_t data[48];
  } command[2];
} TriggerEffectParam;
_Static_assert(sizeof(TriggerEffectParam) == 120, "PS5 trigger effect parameter is 120 bytes");

static int g_handles[MAX_HANDLES];
static int g_handle_count;
static int g_last_enabled = -1;
static int g_init_tried;

static void add_handle(int handle) {
  if(handle < 0) return;
  for(int i = 0; i < g_handle_count; i++) if(g_handles[i] == handle) return;
  if(g_handle_count < MAX_HANDLES) g_handles[g_handle_count++] = handle;
}

void PortDualSense_Init(void) {
  if(g_init_tried) return;
  g_init_tried = 1;
  g_handle_count = 0;

  int32_t users[4] = { -1, -1, -1, -1 };
  int32_t initial = -1;
  bool have_list = false;
  if(sceUserServiceGetLoginUserIdList(users) == 0) {
    have_list = true;
  } else {
    users[0] = -1; users[1] = -1; users[2] = -1; users[3] = -1;
    if(sceUserServiceGetInitialUser(&initial) == 0) users[0] = initial;
    else if(sceUserServiceGetForegroundUser(&initial) == 0) users[0] = initial;
  }
  if(!have_list) users[0] = initial;

  for(int u = 0; u < 4; u++) {
    int32_t user = users[u];
    if(user < 0) continue;
    for(int index = 0; index < 2; index++) {
      int handle = scePadGetHandle(user, 0, index);
      if(handle < 0 && index == 0 && g_handle_count == 0) {
        /* SDL usually opened it first; only open if no handle was found. */
        sceUserServiceInitialize(NULL);
        scePadInit();
        handle = scePadGetHandle(user, 0, index);
        if(handle < 0) handle = scePadOpen(user, 0, index, NULL);
      }
      add_handle(handle);
    }
  }
  fprintf(stderr, "[TMNT] DualSense triggers: %d native pad handle(s)\n", g_handle_count);
}

void PortDualSense_LogHandles(void) {
  fprintf(stderr, "[TMNT] DualSense triggers: handles");
  for(int i = 0; i < g_handle_count; i++) fprintf(stderr, " %d", g_handles[i]);
  fprintf(stderr, "\n");
}

void PortDualSense_SetTriggers(int enabled) {
  if(enabled == g_last_enabled) return;
  g_last_enabled = enabled;
  if(g_handle_count == 0) return;
  TriggerEffectParam effect;
  memset(&effect, 0, sizeof effect);
  effect.trigger_mask = 3; /* L2 | R2 */
  effect.command[0].mode = enabled ? 1 : 0; /* feedback */
  effect.command[0].data[0] = 8;            /* start position */
  effect.command[0].data[1] = 3;            /* strength */
  effect.command[1].mode = enabled ? 1 : 0;
  effect.command[1].data[0] = 7;
  effect.command[1].data[1] = 5;
  int failures = 0;
  for(int i = 0; i < g_handle_count; i++) {
    if(scePadSetTriggerEffect(g_handles[i], &effect) != 0) failures++;
  }
  fprintf(stderr, "[TMNT] DualSense triggers: %s (%d handle%s, %d error%s)\n",
          enabled ? "resistance on" : "off", g_handle_count, g_handle_count == 1 ? "" : "s",
          failures, failures == 1 ? "" : "s");
}
