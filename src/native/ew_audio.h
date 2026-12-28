#ifndef EMBERWILD_AUDIO_H
#define EMBERWILD_AUDIO_H
/* Optional native audio backend. Failure leaves the game playable. */
int ew_audio_init(void);
void ew_audio_update(int realm, float movement, int discovered, int transition);
void ew_audio_set_volume(float volume);
void ew_audio_set_muted(int muted);
int ew_audio_muted(void);
float ew_audio_volume(void);
void ew_audio_set_ambient_muted(int muted);
int ew_audio_ambient_muted(void);
void ew_audio_set_music_muted(int muted);
int ew_audio_music_muted(void);
void ew_audio_set_music_volume(float volume);
float ew_audio_music_volume(void);
void ew_audio_cycle_station(void);
int ew_audio_music_station(void);
const char* ew_audio_music_title(void);
void ew_audio_release(void);
#endif
