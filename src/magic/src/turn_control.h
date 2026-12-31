#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// In a two-seat duel, either seat can control the other's next non-skipped
// turn. Only input ownership changes. All game actions use the original seat.
typedef struct {
  unsigned pending;
  unsigned active;
  /* Seats taken by a person on another device (online duels). The engine asks
     such a person as it asks the local one. */
  unsigned remote;
} TurnControl;
extern TurnControl duel_turn_control;

/* Whether a person on another device sits in this seat. */
#define SEAT_IS_REMOTE(seat) ((duel_turn_control.remote >> (seat)) & 1u)

static inline void control_next_turn(int target)
{
  duel_turn_control.pending |= 1u << target;
}

/* The seat whose player makes this seat's decisions. */
static inline int seat_controller(int seat)
{
  return (unsigned)seat < 2 && (duel_turn_control.active & (1u << seat)) ? 1 - seat : seat;
}

/* The same as the engine's input paths see it: 0 is "ask a person". */
static inline int decision_player(int seat)
{
  int controller = seat_controller(seat);
  return (unsigned)controller < 2 && (duel_turn_control.remote & (1u << controller)) ? 0 : controller;
}

#ifdef __cplusplus
}
#endif
