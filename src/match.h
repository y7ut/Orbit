#pragma once
#include "orbit.h"
enum MatchState {
  M_IDLE,
  M_OFFLINE,
  M_CONNECTING,
  M_LOADING,
  M_READY,
  M_EMPTY,
  M_FAILED,
  M_LIMIT,
  M_WRITE
};
typedef struct {
  char title[160], artist[128], album[160], text[65536];
  int seconds;
} Candidate;
#define MAX_RESULTS 12
extern Candidate candidates[MAX_RESULTS];
extern int results;
extern int match_test_offline;
extern enum MatchState match_state;
void match_start(const Track *t);
void match_cancel(void);
int match_poll(void);
int match_parse(const Track *t, const char *json);
int match_save(const Track *t, int index);
int match_read(const Track *t, char *buf, int size);
