#pragma once

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
  uint32_t duration;
  uint16_t  freq;
} sound_note_t;

void squeker_Init(void);

void squeker_Play(const sound_note_t *p_sequence, uint8_t notes);

void squeker_Stop(void);

#ifdef __cplusplus
}
#endif