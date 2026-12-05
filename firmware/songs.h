#pragma once
// Public-domain love-song melodies for the buzzer, and OLED animations that play along.
// Melody format: "<note><#|b><octave>:<1|2|4|8|16>[.]" separated by spaces, "R" = rest. Quarter note = 60000/bpm ms.
// Order must match SONGS / ANIMS in cloud/src/page.html.

struct Song { const char *name; int bpm; const char *notes; };

const Song SONGS[] = {
  {"Fur Elise", 100,
   "E5:16 D#5:16 E5:16 D#5:16 E5:16 B4:16 D5:16 C5:16 A4:8 R:16 C4:16 E4:16 A4:16 B4:8 R:16 E4:16 G#4:16 B4:16 "
   "C5:8 R:16 E4:16 E5:16 D#5:16 E5:16 D#5:16 E5:16 B4:16 D5:16 C5:16 A4:8 R:16 C4:16 E4:16 A4:16 "
   "B4:8 R:16 E4:16 C5:16 B4:16 A4:8 R:16 B4:16 C5:16 D5:16 E5:8. G4:16 F5:16 E5:16 D5:8. F4:16 E5:16 D5:16 "
   "C5:8. E4:16 D5:16 C5:16 B4:8 R:16 E4:16 E5:16 R:16 R:16 E5:16 E6:16 R:16 R:16 D#5:16 E5:16 R:16 R:16 D#5:16 "
   "E5:16 D#5:16 E5:16 D#5:16 E5:16 B4:16 D5:16 C5:16 A4:8 R:16 C4:16 E4:16 A4:16 B4:8 R:16 E4:16 C5:16 B4:16 A4:4"},
  {"Greensleeves", 136,
   "A4:8 C5:4 D5:8 E5:8. F5:16 E5:8 D5:4 B4:8 G4:8. A4:16 B4:8 C5:4 A4:8 A4:8. G#4:16 A4:8 B4:4 G#4:8 E4:4 "
   "A4:8 C5:4 D5:8 E5:8. F5:16 E5:8 D5:4 B4:8 G4:8. A4:16 B4:8 C5:8. B4:16 A4:8 G#4:8. F#4:16 G#4:8 A4:4. A4:4. "
   "G5:4. G5:8. F#5:16 E5:8 D5:4 B4:8 G4:8. A4:16 B4:8 C5:4 A4:8 A4:8. G#4:16 A4:8 B4:4 G#4:8 E4:4. "
   "G5:4. G5:8. F#5:16 E5:8 D5:4 B4:8 G4:8. A4:16 B4:8 C5:8. B4:16 A4:8 G#4:8. F#4:16 G#4:8 A4:4. A4:4."},
  {"Canon in D", 100,
   "F#5:2 E5:2 D5:2 C#5:2 B4:2 A4:2 B4:2 C#5:2 D5:4 C#5:4 B4:4 A4:4 G4:4 F#4:4 G4:4 E4:4 "
   "D4:8 F#4:8 A4:8 G4:8 F#4:8 D4:8 F#4:8 E4:8 D4:8 B3:8 D4:8 A4:8 G4:8 B4:8 A4:8 G4:8 F#4:4 E4:4 D4:2."},
  {"Love Me Tender", 80,
   "D4:4 G4:4 F#4:4 G4:4 A4:4 E4:4 A4:2 G4:4 F#4:4 E4:4 F#4:4 G4:1 "
   "D4:4 G4:4 F#4:4 G4:4 A4:4 E4:4 A4:2 G4:4 F#4:4 E4:4 F#4:4 G4:1"},
  {"Daisy Bell", 160,
   "D5:2. B4:2. G4:2. D4:2. E4:4 F#4:4 G4:4 E4:2 G4:4 D4:2. R:4 "
   "A4:2. D5:2. B4:2. G4:2. E4:4 F#4:4 G4:4 A4:2 B4:4 A4:2. R:4 "
   "B4:4 C5:4 B4:4 A4:2 D5:4 B4:4 A4:4 G4:2. A4:4 B4:2 G4:4 E4:2 G4:4 E4:4 D4:2. "
   "D4:4 G4:2 B4:4 A4:2 D4:4 G4:2 B4:4 A4:4 B4:4 C5:4 D5:4 B4:4 G4:4 A4:2 D4:4 G4:2."},
  {"Here Comes the Bride", 70,
   "C4:4 F4:8. F4:16 F4:2 C4:4 G4:8. E4:16 F4:2 C4:4 F4:8. Bb4:16 Bb4:4 A4:8. G4:16 F4:8. E4:16 F4:8. G4:16 F4:2."},
};
const int SONG_COUNT = sizeof(SONGS) / sizeof(SONGS[0]);
const int OCTAVE_UP = 1;  // buzzer is loudest around 1-3 kHz, so lift everything an octave

// Parses the next token at *p. Returns false at end. freq 0 = rest.
bool nextNote(const char *&p, float beatMs, float &freq, uint32_t &ms) {
  while (*p == ' ') p++;
  if (!*p) return false;
  static const int SEMI[] = {9, 11, 0, 2, 4, 5, 7};  // A B C D E F G
  freq = 0;
  if (*p == 'R') p++;
  else {
    int s = SEMI[*p++ - 'A'];
    if (*p == '#') { s++; p++; } else if (*p == 'b') { s--; p++; }
    int oct = *p++ - '0' + OCTAVE_UP;
    freq = 440.0f * powf(2, (s - 9 + 12 * (oct - 4)) / 12.0f);
  }
  p++;  // ':'
  int den = strtol(p, (char **)&p, 10);
  ms = beatMs * 4 / den;
  if (*p == '.') { ms = ms * 3 / 2; p++; }
  return true;
}

// ---- animations: draw(t = ms since start, beat = ms since current note began) ----

void heart(U8G2 &d, int cx, int cy, int r) {
  if (r < 1) r = 1;
  d.drawDisc(cx - r, cy, r);
  d.drawDisc(cx + r, cy, r);
  d.drawTriangle(cx - 2 * r, cy + 1, cx + 2 * r, cy + 1, cx, cy + 2 * r + r / 2);
}

void animBeat(U8G2 &d, uint32_t t, uint32_t beat) {
  int r = 9 + 4 * expf(-(float)beat / 120.0f);  // swells on every note
  heart(d, 64, 26, r);
}

void animFloat(U8G2 &d, uint32_t t, uint32_t beat) {
  for (int i = 0; i < 7; i++) {
    int speed = 12 + i * 5, x = 10 + i * 18 + 6 * sinf(t / 400.0f + i);
    int y = 72 - (int)((t * speed / 1000 + i * 23) % 90);
    heart(d, x, y, 2 + i % 3);
  }
}

void animLetter(U8G2 &d, uint32_t t, uint32_t beat) {
  int open = min<uint32_t>(t, 1200) * 14 / 1200;  // flap folds up over the first 1.2 s
  d.drawFrame(34, 30, 60, 32);
  d.drawLine(34, 61, 64, 44);
  d.drawLine(93, 61, 64, 44);
  d.drawLine(34, 30, 64, 30 + 14 - 2 * open + 1);
  d.drawLine(93, 30, 64, 30 + 14 - 2 * open + 1);
  if (t > 1200) {
    int rise = min<uint32_t>(t - 1200, 1000) * 26 / 1000;
    heart(d, 64, 34 - rise, 5 + 2 * expf(-(float)beat / 120.0f));
  }
}

void animSparkle(U8G2 &d, uint32_t t, uint32_t beat) {
  randomSeed(t / 150);  // new twinkle pattern every 150 ms
  for (int i = 0; i < 9; i++) {
    int x = random(4, 124), y = random(2, 62), s = random(1, 4);
    if (y > 22 && y < 42) continue;  // keep the text clear
    d.drawHLine(x - s, y, 2 * s + 1);
    d.drawVLine(x, y - s, 2 * s + 1);
  }
  d.setFont(u8g2_font_10x20_tr);
  d.drawStr((128 - d.getStrWidth("I miss you")) / 2, 38, "I miss you");
}

typedef void (*Anim)(U8G2 &, uint32_t, uint32_t);
const Anim ANIMS[] = {animBeat, animFloat, animLetter, animSparkle};
const int ANIM_COUNT = sizeof(ANIMS) / sizeof(ANIMS[0]);
