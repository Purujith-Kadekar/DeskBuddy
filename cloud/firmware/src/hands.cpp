// ============================================================
//  hands.cpp - hand poses are accepted but NOT drawn
//
//  User decision 2026-12-07: the desk companion must have NO hands
//  and NO arm/elbow lines. The pose names and handIndexByName() are
//  kept so serial/web FACE commands still parse, but nothing is
//  rendered — the face is the only thing on the panel.
// ============================================================
#include <Arduino.h>
#include "hands.h"

const char* const HAND_NAMES[HP_COUNT] = {
  "rest", "rest-low", "rest-folded", "wave-right", "wave-left", "wave-both",
  "raise-right", "raise-left", "point-up", "clap", "typing", "present",
  "rub-chin", "facepalm", "thumbs-up"
};

int handIndexByName(const char* n) {
  if (!n) return HP_COUNT;
  for (uint8_t i = 0; i < HP_COUNT; i++)
    if (!strcmp(HAND_NAMES[i], n)) return (int)i;
  return HP_COUNT;
}

void handsDraw(U8G2& g, uint8_t pose, float t, int faceCy) {
  (void)g; (void)pose; (void)t; (void)faceCy;
  // Deliberately empty: no hands, no arms.
}
