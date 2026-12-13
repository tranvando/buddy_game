#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <math.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define OLED_ADDR 0x3C

#define SDA_PIN 8
#define SCL_PIN 9
#define TOUCH_PIN 10

#define AUTO_SLEEP_MS 45000UL

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// --- Touch button on GPIO 10 ---
int idleState = LOW;
bool lastTouch = false;
unsigned long pressStartTime = 0;
bool longPressHandled = false;
unsigned long lastActivityMs = 0;
bool screenSleeping = false;

// --- Modes ---
enum AppMode {
  MODE_BUDDY = 0,
  MODE_DINO,
  MODE_FLAPPY,
  MODE_DODGE,
  MODE_CATCH,
  MODE_DICE,
  MODE_COIN,
  MODE_REFLEX,
  MODE_BREATHE,
  MODE_COUNT
};
int currentMode = MODE_BUDDY;

// --- Buddy (0..8: Normal, Happy, Heart, Surprised, Sleepy, Angry, Love, Cool, Dizzy) ---
int buddyMood = 0;
unsigned long lastBlinkTrigger = 0;
unsigned long nextBlinkInterval = 2400;
int blinkAnimType = 0; // 0: both eyes, 1: wink right, 2: wink left, 3: double blink
int lookDir = 0;       // -1: left, 0: center, 1: right
unsigned long lastLookTick = 0;

// --- Dino game ---
float dinoY = 36, dinoVel = 0;
int dinoLegFrame = 0;
unsigned long lastLegTick = 0;
float cactusX = 128;
int cactusType = 0;
int dinoScore = 0;
bool dinoOver = false;
int groundOffset = 0;

// --- Flappy game (tuned for easier & smoother play) ---
float birdY = 28, birdVel = 0;
float pipeX = 128;
int pipeGapTop = 12;
int pipeGapH = 34;     // Widened gap from 22 -> 34
int flappyScore = 0;
bool flappyOver = false;

// --- Lane dodge game ---
int playerLane = 1;
float blockX = 128;
int blockLane = 0;
int dodgeScore = 0;
float dodgeSpeed = 3.6;
bool dodgeOver = false;

// --- Catch game ---
float basketX = 52;
int basketDir = 1;
float dropX = 64;
float dropY = 10;
float dropSpeed = 2.6;
int catchScore = 0;
bool catchOver = false;

// --- Single-angle 3D cube dice ---
int diceFace = 6;
int diceShakeFrames = 0;
int diceShakeX = 0;
unsigned long lastDiceTick = 0;

// --- Coin flip (0 = HEADS, 1 = TAILS) ---
int coinSide = 0;
int coinFlipFrames = 0;
unsigned long lastCoinTick = 0;

// --- Reflex game ---
int reflexState = 0;
unsigned long reflexWaitStart = 0;
unsigned long reflexWaitTarget = 0;
unsigned long reflexGoTime = 0;
unsigned long reflexMs = 0;

// --- Breathing guide ---
unsigned long breathStartMs = 0;

void wakeScreen() {
  if (screenSleeping) {
    display.ssd1306_command(SSD1306_DISPLAYON);
    screenSleeping = false;
  }
  lastActivityMs = millis();
}

void resetReflex() {
  reflexState = 0;
  reflexWaitStart = millis();
  reflexWaitTarget = random(1400, 3400);
}

void resetAllGames() {
  dinoY = 36; dinoVel = 0; dinoLegFrame = 0;
  cactusX = 128; cactusType = random(0, 3); dinoScore = 0; dinoOver = false;

  birdY = 28; birdVel = 0;
  pipeX = 128; pipeGapTop = random(8, 22); flappyScore = 0; flappyOver = false;

  playerLane = 1; blockX = 128; blockLane = random(0, 2);
  dodgeScore = 0; dodgeSpeed = 3.6; dodgeOver = false;

  basketX = 52; basketDir = 1;
  dropX = random(12, 114); dropY = 10; dropSpeed = 2.6;
  catchScore = 0; catchOver = false;

  resetReflex();
}

int readButtonEvent() {
  bool pressed = (digitalRead(TOUCH_PIN) != idleState);
  int event = 0;

  if (pressed && !lastTouch) {
    pressStartTime = millis();
    longPressHandled = false;
    if (screenSleeping) {
      wakeScreen();
      longPressHandled = true;
      event = 3;
    } else {
      lastActivityMs = millis();
    }
  } else if (pressed && !longPressHandled && (millis() - pressStartTime > 750)) {
    longPressHandled = true;
    lastActivityMs = millis();
    event = 2;
  } else if (!pressed && lastTouch) {
    if (!longPressHandled && (millis() - pressStartTime > 25)) {
      lastActivityMs = millis();
      event = 1;
    }
  }
  lastTouch = pressed;
  return event;
}

void showBanner(const char* title) {
  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE);
  int16_t x1, y1; uint16_t w, h;
  display.getTextBounds(title, 0, 0, &x1, &y1, &w, &h);
  display.setCursor((SCREEN_WIDTH - w) / 2, (SCREEN_HEIGHT - h) / 2);
  display.print(title);
  display.display();
  delay(350);
}

void drawHeart(int cx, int cy, int size) {
  display.fillCircle(cx - size / 2, cy - size / 4, size / 2, SSD1306_WHITE);
  display.fillCircle(cx + size / 2, cy - size / 4, size / 2, SSD1306_WHITE);
  display.fillTriangle(cx - size, cy - size / 6, cx + size, cy - size / 6, cx, cy + size, SSD1306_WHITE);
}

void drawCrossEye(int cx, int cy, int r) {
  display.drawLine(cx - r, cy - r, cx + r, cy + r, SSD1306_WHITE);
  display.drawLine(cx + r, cy - r, cx - r, cy + r, SSD1306_WHITE);
  display.drawLine(cx - r + 1, cy - r, cx + r + 1, cy + r, SSD1306_WHITE);
  display.drawLine(cx + r - 1, cy - r, cx - r - 1, cy + r, SSD1306_WHITE);
}

// --- 1. BUDDY WITH MULTIPLE BLINK EFFECTS & FACES ---
void drawBuddy(int btnEvent) {
  unsigned long now = millis();
  if (btnEvent == 1) {
    buddyMood = (buddyMood + 1) % 9;
    lastBlinkTrigger = now;
    blinkAnimType = 2; // Quick wink on mood change
    nextBlinkInterval = 1800;
  }

  // Subtle eye glance every ~1.7s
  if (now - lastLookTick > 1700) {
    lastLookTick = now;
    lookDir = random(-1, 2);
  }

  // Trigger blink pattern
  if (now - lastBlinkTrigger > nextBlinkInterval) {
    lastBlinkTrigger = now;
    blinkAnimType = random(0, 4); // 0: both, 1: left wink, 2: right wink, 3: double blink
    nextBlinkInterval = random(2000, 3800);
  }

  unsigned long elapsed = now - lastBlinkTrigger;
  bool leftClosed = false;
  bool rightClosed = false;

  if (blinkAnimType == 0) {
    // Smooth two-step close & open (0..180ms)
    if (elapsed < 180) { leftClosed = true; rightClosed = true; }
  } else if (blinkAnimType == 1) {
    if (elapsed < 220) { leftClosed = true; }
  } else if (blinkAnimType == 2) {
    if (elapsed < 220) { rightClosed = true; }
  } else if (blinkAnimType == 3) {
    // Double blink: 0..90ms and 160..250ms
    if ((elapsed < 90) || (elapsed >= 160 && elapsed < 250)) {
      leftClosed = true; rightClosed = true;
    }
  }

  int lx = 26 + lookDir * 3;
  int rx = 78 + lookDir * 3;

  display.clearDisplay();

  switch (buddyMood) {
    case 0: // Normal with blink & glance
      if (leftClosed) display.fillRect(lx, 31, 24, 3, SSD1306_WHITE);
      else display.fillRoundRect(lx, 20, 24, 22, 6, SSD1306_WHITE);

      if (rightClosed) display.fillRect(rx, 31, 24, 3, SSD1306_WHITE);
      else display.fillRoundRect(rx, 20, 24, 22, 6, SSD1306_WHITE);
      break;

    case 1: // Happy (^ ^) with occasional blink
      if (leftClosed) display.fillRect(26, 31, 24, 3, SSD1306_WHITE);
      else {
        display.fillRoundRect(26, 22, 24, 18, 8, SSD1306_WHITE);
        display.fillRect(24, 32, 28, 10, SSD1306_BLACK);
      }
      if (rightClosed) display.fillRect(78, 31, 24, 3, SSD1306_WHITE);
      else {
        display.fillRoundRect(78, 22, 24, 18, 8, SSD1306_WHITE);
        display.fillRect(76, 32, 28, 10, SSD1306_BLACK);
      }
      break;

    case 2: // Heart eyes
      drawHeart(38, 29, 12);
      drawHeart(90, 29, 12);
      break;

    case 3: // Surprised (O O)
      display.drawCircle(38, 30, 12, SSD1306_WHITE);
      display.drawCircle(90, 30, 12, SSD1306_WHITE);
      if (!leftClosed) display.fillCircle(38 + lookDir * 2, 30, 4, SSD1306_WHITE);
      if (!rightClosed) display.fillCircle(90 + lookDir * 2, 30, 4, SSD1306_WHITE);
      break;

    case 4: // Sleepy (- - zZ)
      display.fillRect(26, 32, 24, 3, SSD1306_WHITE);
      display.fillRect(78, 32, 24, 3, SSD1306_WHITE);
      display.setTextSize(1);
      display.setTextColor(SSD1306_WHITE);
      display.setCursor(108, 10);
      display.print("zZ");
      break;

    case 5: // Angry
      display.fillRoundRect(26, 23, 24, 18, 5, SSD1306_WHITE);
      display.fillRoundRect(78, 23, 24, 18, 5, SSD1306_WHITE);
      display.fillTriangle(24, 18, 52, 27, 24, 28, SSD1306_BLACK);
      display.fillTriangle(104, 18, 76, 27, 104, 28, SSD1306_BLACK);
      break;

    case 6: // Love (blush + hearts)
      drawHeart(36, 27, 10);
      drawHeart(92, 27, 10);
      display.fillCircle(24, 42, 3, SSD1306_WHITE);
      display.fillCircle(104, 42, 3, SSD1306_WHITE);
      break;

    case 7: // Cool (sunglasses)
      display.fillRect(20, 22, 36, 16, SSD1306_WHITE);
      display.fillRect(72, 22, 36, 16, SSD1306_WHITE);
      display.fillRect(56, 25, 16, 4, SSD1306_WHITE);
      display.drawLine(14, 24, 20, 25, SSD1306_WHITE);
      display.drawLine(108, 25, 114, 24, SSD1306_WHITE);
      display.drawLine(28, 35, 36, 25, SSD1306_BLACK);
      display.drawLine(80, 35, 88, 25, SSD1306_BLACK);
      break;

    case 8: // Dizzy (X O)
      drawCrossEye(38, 30, 7);
      display.drawCircle(90, 30, 9, SSD1306_WHITE);
      display.fillCircle(90, 30, 3, SSD1306_WHITE);
      break;
  }

  display.display();
}

// --- 2. DINO ---
void drawDinoSprite(int x, int y, int legFrame, bool dead) {
  display.fillTriangle(x, y + 8, x + 6, y + 6, x + 6, y + 14, SSD1306_WHITE);
  display.fillRect(x + 5, y + 5, 11, 12, SSD1306_WHITE);
  display.fillRect(x + 11, y - 3, 11, 11, SSD1306_WHITE);
  display.fillRect(x + 17, y + 1, 7, 5, SSD1306_WHITE);
  display.fillRect(x + 15, y + 11, 4, 2, SSD1306_WHITE);
  display.fillRect(x + 17, y + 11, 2, 4, SSD1306_WHITE);

  if (dead) {
    display.drawLine(x + 14, y, x + 17, y + 3, SSD1306_BLACK);
    display.drawLine(x + 17, y, x + 14, y + 3, SSD1306_BLACK);
  } else {
    display.fillRect(x + 15, y, 2, 2, SSD1306_BLACK);
  }

  if (legFrame == 0) {
    display.fillRect(x + 7, y + 17, 3, 5, SSD1306_WHITE);
    display.fillRect(x + 12, y + 17, 3, 2, SSD1306_WHITE);
  } else {
    display.fillRect(x + 7, y + 17, 3, 2, SSD1306_WHITE);
    display.fillRect(x + 12, y + 17, 3, 5, SSD1306_WHITE);
  }
}

void drawCactusSprite(int x, int groundY, int type) {
  int h = (type == 2) ? 18 : 13;
  int topY = groundY - h;
  display.fillRect(x + 3, topY, 4, h, SSD1306_WHITE);
  display.fillRect(x, topY + 4, 3, 2, SSD1306_WHITE);
  display.fillRect(x, topY + 2, 2, 4, SSD1306_WHITE);
  display.fillRect(x + 7, topY + 6, 3, 2, SSD1306_WHITE);
  display.fillRect(x + 8, topY + 3, 2, 5, SSD1306_WHITE);

  if (type == 1) {
    display.fillRect(x + 13, groundY - 11, 4, 11, SSD1306_WHITE);
    display.fillRect(x + 17, groundY - 7, 3, 2, SSD1306_WHITE);
  }
}

void drawDinoMode(int btnEvent) {
  int groundY = 58;
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  if (dinoOver) {
    drawDinoSprite(16, (int)dinoY, 0, true);
    drawCactusSprite((int)cactusX, groundY, cactusType);
    display.drawLine(0, groundY, 127, groundY, SSD1306_WHITE);
    display.fillRect(18, 12, 92, 34, SSD1306_BLACK);
    display.drawRect(18, 12, 92, 34, SSD1306_WHITE);
    display.setCursor(34, 17); display.print("GAME OVER");
    display.setCursor(28, 30); display.printf("Score: %d", dinoScore);
    if (btnEvent == 1) resetAllGames();
    display.display();
    return;
  }

  if (btnEvent == 1 && dinoY >= 36) dinoVel = -7.6;
  dinoY += dinoVel;
  dinoVel += 0.72;
  if (dinoY > 36) { dinoY = 36; dinoVel = 0; }

  if (dinoY >= 36 && millis() - lastLegTick > 90) {
    dinoLegFrame = (dinoLegFrame + 1) % 2;
    lastLegTick = millis();
  }

  float speed = 4.2 + min(dinoScore / 10, 4) * 0.5;
  cactusX -= speed;
  groundOffset = (groundOffset + (int)speed) % 16;

  if (cactusX < -18) {
    cactusX = 128 + random(0, 24);
    cactusType = random(0, 3);
    dinoScore++;
  }

  int hitW = (cactusType == 1) ? 16 : 8;
  int hitH = (cactusType == 2) ? 16 : 12;
  if (cactusX < 34 && cactusX + hitW > 20 && (int)dinoY + 20 > groundY - hitH) {
    dinoOver = true;
  }

  display.drawLine(0, groundY, 127, groundY, SSD1306_WHITE);
  for (int gx = -groundOffset; gx < 128; gx += 16) {
    display.drawPixel(gx + 3, groundY + 3, SSD1306_WHITE);
    display.drawPixel(gx + 10, groundY + 5, SSD1306_WHITE);
  }

  drawDinoSprite(16, (int)dinoY, dinoLegFrame, false);
  drawCactusSprite((int)cactusX, groundY, cactusType);
  display.setCursor(74, 2);
  display.printf("%04d", dinoScore);
  display.display();
}

// --- 3. FLAPPY (EASIER GAP & GENTLE PHYSICS) ---
void drawFlappyMode(int btnEvent) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  if (flappyOver) {
    display.setCursor(28, 16); display.print("GAME OVER");
    display.setCursor(28, 30); display.printf("Score: %d", flappyScore);
    display.setCursor(24, 46); display.print("Tap to retry");
    if (btnEvent == 1) resetAllGames();
    display.display();
    return;
  }

  if (btnEvent == 1) {
    birdVel = -3.6f;
  }
  birdY += birdVel;
  birdVel += 0.34f;
  if (birdVel > 4.2f) birdVel = 4.2f;

  pipeX -= 2.3f;
  if (pipeX < -14) {
    pipeX = 128;
    pipeGapTop = random(7, 64 - pipeGapH - 7);
    flappyScore++;
  }

  if (birdY < 4) { birdY = 4; birdVel = 0; }
  if (birdY > 60) flappyOver = true;

  // Forgiving hitbox
  if (pipeX < 25 && pipeX + 10 > 19) {
    if (birdY - 2 < pipeGapTop || birdY + 2 > pipeGapTop + pipeGapH) {
      flappyOver = true;
    }
  }

  display.fillCircle(22, (int)birdY, 4, SSD1306_WHITE);
  display.fillTriangle(26, (int)birdY - 1, 26, (int)birdY + 2, 30, (int)birdY, SSD1306_WHITE);

  display.fillRect((int)pipeX, 0, 12, pipeGapTop, SSD1306_WHITE);
  int botY = pipeGapTop + pipeGapH;
  if (botY < 64) {
    display.fillRect((int)pipeX, botY, 12, 64 - botY, SSD1306_WHITE);
  }

  display.setCursor(2, 1);
  display.printf("Score:%d", flappyScore);
  display.display();
}

// --- 4. DODGE ---
void drawDodgeMode(int btnEvent) {
  int laneY[2] = {22, 44};
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  if (dodgeOver) {
    display.setCursor(30, 16); display.print("GAME OVER");
    display.setCursor(28, 30); display.printf("Score: %d", dodgeScore);
    display.setCursor(24, 46); display.print("Tap to retry");
    if (btnEvent == 1) resetAllGames();
    display.display();
    return;
  }

  if (btnEvent == 1) playerLane = 1 - playerLane;

  blockX -= dodgeSpeed;
  if (blockX < -14) {
    blockX = 128;
    blockLane = random(0, 2);
    dodgeScore++;
    dodgeSpeed = min(7.5f, 3.6f + dodgeScore * 0.12f);
  }

  if (blockX < 28 && blockX > 10 && playerLane == blockLane) dodgeOver = true;

  for (int x = 0; x < 128; x += 8) {
    display.drawLine(x, 33, x + 4, 33, SSD1306_WHITE);
  }
  display.drawLine(0, 11, 127, 11, SSD1306_WHITE);
  display.drawLine(0, 55, 127, 55, SSD1306_WHITE);

  int py = laneY[playerLane];
  display.fillTriangle(14, py - 5, 14, py + 5, 26, py, SSD1306_WHITE);

  int by = laneY[blockLane];
  display.fillRect((int)blockX, by - 5, 10, 10, SSD1306_WHITE);
  display.drawPixel((int)blockX + 2, by - 2, SSD1306_BLACK);
  display.drawPixel((int)blockX + 6, by + 2, SSD1306_BLACK);

  display.setCursor(2, 1);
  display.printf("Score:%d", dodgeScore);
  display.display();
}

// --- 5. CATCH ---
void drawCatchMode(int btnEvent) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  if (catchOver) {
    display.setCursor(30, 16); display.print("GAME OVER");
    display.setCursor(28, 30); display.printf("Score: %d", catchScore);
    display.setCursor(24, 46); display.print("Tap to retry");
    if (btnEvent == 1) resetAllGames();
    display.display();
    return;
  }

  if (btnEvent == 1) basketDir = -basketDir;

  basketX += basketDir * 4.4f;
  if (basketX < 2) { basketX = 2; basketDir = 1; }
  if (basketX > 102) { basketX = 102; basketDir = -1; }

  dropY += dropSpeed;
  if (dropY >= 50 && dropY <= 56) {
    if (dropX + 6 >= basketX && dropX <= basketX + 24) {
      catchScore++;
      dropY = 10;
      dropX = random(10, 116);
      dropSpeed = min(5.8f, 2.6f + catchScore * 0.1f);
    }
  }

  if (dropY > 62) catchOver = true;

  display.fillRect((int)dropX, (int)dropY, 6, 6, SSD1306_WHITE);
  display.fillRect((int)basketX, 55, 24, 5, SSD1306_WHITE);

  display.setCursor(2, 1);
  display.printf("Score:%d", catchScore);
  display.display();
}

// --- 6. SINGLE-ANGLE 3D CUBE DICE ---
void drawFrontDots(int face, int fx, int fy, int size) {
  int r = 2;
  int cx = fx + size / 2;
  int cy = fy + size / 2;
  int off = size / 4;

  if (face == 1 || face == 3 || face == 5) display.fillCircle(cx, cy, r, SSD1306_WHITE);
  if (face >= 2) {
    display.fillCircle(cx - off, cy - off, r, SSD1306_WHITE);
    display.fillCircle(cx + off, cy + off, r, SSD1306_WHITE);
  }
  if (face >= 4) {
    display.fillCircle(cx + off, cy - off, r, SSD1306_WHITE);
    display.fillCircle(cx - off, cy + off, r, SSD1306_WHITE);
  }
  if (face == 6) {
    display.fillCircle(cx - off, cy, r, SSD1306_WHITE);
    display.fillCircle(cx + off, cy, r, SSD1306_WHITE);
  }
}

void drawSingleAngleCube(int centerX, int centerY, int size, int faceVal) {
  int depthX = 10;
  int depthY = -8;

  int fx0 = centerX - (size + depthX) / 2;
  int fy0 = centerY - (size - depthY) / 2 + 4;
  int fx1 = fx0 + size;
  int fy1 = fy0 + size;

  int tx0 = fx0 + depthX;
  int ty0 = fy0 + depthY;
  int tx1 = fx1 + depthX;
  int ty1 = fy1 + depthY;

  display.fillTriangle(fx0, fy0, tx0, ty0, tx1, ty0, SSD1306_WHITE);
  display.fillTriangle(fx0, fy0, tx1, ty0, fx1, fy0, SSD1306_WHITE);

  display.fillTriangle(fx1, fy0, tx1, ty0, tx1, ty1, SSD1306_WHITE);
  display.fillTriangle(fx1, fy0, tx1, ty1, fx1, fy1, SSD1306_WHITE);

  display.fillRect(fx0, fy0, size, size, SSD1306_BLACK);
  display.drawRect(fx0, fy0, size, size, SSD1306_WHITE);
  drawFrontDots(faceVal, fx0, fy0, size);

  display.drawLine(fx0, fy0, tx0, ty0, SSD1306_WHITE);
  display.drawLine(fx1, fy0, tx1, ty0, SSD1306_WHITE);
  display.drawLine(fx1, fy1, tx1, ty1, SSD1306_WHITE);
  display.drawLine(tx0, ty0, tx1, ty0, SSD1306_WHITE);
  display.drawLine(tx1, ty0, tx1, ty1, SSD1306_WHITE);
}

void drawDiceMode(int btnEvent) {
  if (btnEvent == 1) {
    diceShakeFrames = 12;
    lastDiceTick = 0;
  }

  if (diceShakeFrames > 0 && millis() - lastDiceTick > 60) {
    diceFace = random(1, 7);
    diceShakeX = (diceShakeFrames % 2 == 0) ? -4 : 4;
    lastDiceTick = millis();
    diceShakeFrames--;
    if (diceShakeFrames == 0) diceShakeX = 0;
  }

  display.clearDisplay();
  drawSingleAngleCube(64 + diceShakeX, 32, 34, diceFace);
  display.display();
}

// --- 7. COIN FLIP ---
void drawCoinMode(int btnEvent) {
  if (btnEvent == 1) {
    coinFlipFrames = 10;
    lastCoinTick = 0;
  }

  if (coinFlipFrames > 0 && millis() - lastCoinTick > 65) {
    coinSide = random(0, 2);
    lastCoinTick = millis();
    coinFlipFrames--;
  }

  display.clearDisplay();
  int rx = (coinFlipFrames > 0 && coinFlipFrames % 2 == 1) ? 8 : 20;
  display.drawEllipse(64, 28, rx, 20, SSD1306_WHITE);
  if (rx > 10) {
    display.drawEllipse(64, 28, rx - 3, 17, SSD1306_WHITE);
  }

  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  const char* label = (coinSide == 0) ? "HEADS" : "TAILS";
  int16_t x1, y1; uint16_t w, h;
  display.getTextBounds(label, 0, 0, &x1, &y1, &w, &h);
  display.setCursor((SCREEN_WIDTH - w) / 2, 54);
  display.print(label);
  display.display();
}

// --- 8. REFLEX TEST ---
void drawReflexMode(int btnEvent) {
  unsigned long now = millis();

  if (reflexState == 0 && now - reflexWaitStart >= reflexWaitTarget) {
    reflexState = 1;
    reflexGoTime = now;
  }

  if (btnEvent == 1) {
    if (reflexState == 0) reflexState = 3;
    else if (reflexState == 1) {
      reflexMs = now - reflexGoTime;
      reflexState = 2;
    } else {
      resetReflex();
    }
  }

  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE);

  if (reflexState == 0) {
    display.setCursor(36, 24);
    display.print("WAIT...");
  } else if (reflexState == 1) {
    display.fillRect(0, 0, 128, 64, SSD1306_WHITE);
    display.setTextColor(SSD1306_BLACK);
    display.setCursor(44, 24);
    display.print("TAP!");
  } else if (reflexState == 2) {
    display.setTextSize(1);
    display.setCursor(28, 14);
    display.print("REACTION TIME");
    display.setTextSize(2);
    display.setCursor(24, 32);
    display.printf("%lu ms", reflexMs);
  } else {
    display.setTextSize(2);
    display.setCursor(14, 24);
    display.print("TOO EARLY");
  }

  display.display();
}

// --- 9. BREATHE GUIDE ---
void drawBreatheMode() {
  unsigned long cycleMs = 8000;
  unsigned long t = (millis() - breathStartMs) % cycleMs;
  bool inhaling = (t < 4000);
  float phase = inhaling ? (t / 4000.0f) : ((8000 - t) / 4000.0f);
  int radius = 8 + (int)(phase * 16.0f);

  display.clearDisplay();
  display.drawCircle(64, 30, radius, SSD1306_WHITE);
  display.drawCircle(64, 30, max(3, radius - 4), SSD1306_WHITE);

  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  const char* txt = inhaling ? "INHALE" : "EXHALE";
  int16_t x1, y1; uint16_t w, h;
  display.getTextBounds(txt, 0, 0, &x1, &y1, &w, &h);
  display.setCursor((SCREEN_WIDTH - w) / 2, 55);
  display.print(txt);
  display.display();
}

bool isIdleSafeMode(int mode) {
  return (mode == MODE_BUDDY || mode == MODE_DICE || mode == MODE_COIN || mode == MODE_BREATHE);
}

void setup() {
  pinMode(TOUCH_PIN, INPUT);
  Wire.begin(SDA_PIN, SCL_PIN);
  display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR);

  randomSeed(esp_random());
  delay(600);
  idleState = digitalRead(TOUCH_PIN);
  lastActivityMs = millis();
  breathStartMs = millis();
}

void loop() {
  int btnEvent = readButtonEvent();
  if (btnEvent == 3) btnEvent = 0;

  if (btnEvent == 2) {
    currentMode = (currentMode + 1) % MODE_COUNT;
    resetAllGames();
    breathStartMs = millis();

    const char* titles[MODE_COUNT] = {
      "BUDDY", "DINO", "FLAPPY", "DODGE", "CATCH", "DICE", "COIN", "REFLEX", "BREATHE"
    };
    showBanner(titles[currentMode]);
    btnEvent = 0;
  }

  if (!screenSleeping && isIdleSafeMode(currentMode) && (millis() - lastActivityMs > AUTO_SLEEP_MS)) {
    display.ssd1306_command(SSD1306_DISPLAYOFF);
    screenSleeping = true;
  }

  if (!screenSleeping) {
    switch (currentMode) {
      case MODE_BUDDY:   drawBuddy(btnEvent); break;
      case MODE_DINO:    drawDinoMode(btnEvent); break;
      case MODE_FLAPPY:  drawFlappyMode(btnEvent); break;
      case MODE_DODGE:   drawDodgeMode(btnEvent); break;
      case MODE_CATCH:   drawCatchMode(btnEvent); break;
      case MODE_DICE:    drawDiceMode(btnEvent); break;
      case MODE_COIN:    drawCoinMode(btnEvent); break;
      case MODE_REFLEX:  drawReflexMode(btnEvent); break;
      case MODE_BREATHE: drawBreatheMode(); break;
    }
  }

  delay(20);
}