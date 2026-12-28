#ifndef EW_PROGRESS_H
#define EW_PROGRESS_H
// Local persistence only; encounter masks and positions.
// Kind 0 region, 1 landmarks, 2 wildlife species, 3 residents.
int ew_progress_open(int proposed_seed);
int ew_progress_marks(int realm,int sx,int sy,int kind);
int ew_progress_mark(int realm,int sx,int sy,int kind,int id);
int ew_progress_count(int kind);
int ew_progress_saved_realm(void);
int ew_progress_saved_x(int realm);
int ew_progress_saved_y(int realm);
void ew_progress_position(int realm,int x,int y);
// 1 saved/no changes/ephemeral replay; 0 failed (session remains playable).
int ew_progress_flush(void);
void ew_progress_close(void);
// 1 writable profile; 0 replay/session-only; -1 corrupt/unavailable/locked.
int ew_progress_storage_status(void);
#ifdef EW_PROGRESS_TESTING
int ew_progress_open_at(const char *dir,int proposed_seed);
#endif
#endif
