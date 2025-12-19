#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DFRobotDFPlayerMini.h>

// ================= DISPLAY =================
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// ================= PINES =================
#define FLAP_BUTTON 2
#define VOL_UP 5
#define VOL_DOWN 18
#define RX2_PIN 16
#define TX2_PIN 17

// ================= DFPLAYER =================
HardwareSerial dfSerial(2);
DFRobotDFPlayerMini reproductor;

// ================= SPRITE =================
#define SPRITE_WIDTH 16
#define SPRITE_HEIGHT 16

static const unsigned char PROGMEM wing_down_bmp[] = {
  B00000000,B00000000,B00000000,B00000000,B00000011,B11000000,
  B00011111,B11110000,B00111111,B00111000,B01111111,B11111110,
  B11111111,B11000001,B11011111,B01111110,B11011111,B01111000,
  B11011111,B01111000,B11001110,B01111000,B11110001,B11110000,
  B01111111,B11100000,B00111111,B11000000,B00000111,B00000000,
  B00000000,B00000000,
};

static const unsigned char PROGMEM wing_up_bmp[] = {
  B00000000,B00000000,B00000000,B00000000,B00000011,B11000000,
  B00011111,B11110000,B00111111,B00111000,B01110001,B11111110,
  B11101110,B11000001,B11011111,B01111110,B11011111,B01111000,
  B11111111,B11111000,B11111111,B11111000,B11111111,B11110000,
  B01111111,B11100000,B00111111,B11000000,B00000111,B00000000,
  B00000000,B00000000,
};

// ================= VARIABLES JUEGO =================
#define GAME_SPEED 50

int game_state = 1;   // 0 = jugando, 1 = game over
int score = 0;
int high_score = 0;

int bird_x = SCREEN_WIDTH / 4;
int bird_y;
int momentum = 0;

int wall_x[2];
int wall_y[2];
int wall_gap = 30;
int wall_width = 10;

// ================= SONIDO =================
bool flap_ready = true;
bool gameover_sound_played = false;
int volumen = 20;  // Volumen inicial 0-30

// ================= DEBOUNCE =================
unsigned long lastFlapTime = 0;
const unsigned long flapDebounce = 150; // ms

// ================= FUNCIONES =================
void screenWipe(int speed);
void textAt(int x, int y, String txt);
void textAtCenter(int y, String txt);
void outlineTextAtCenter(int y, String txt);
void boldTextAtCenter(int y, String txt);

// ================= SETUP =================
void setup() {
  Serial.begin(115200);

  // OLED
  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  display.clearDisplay();
  display.setTextColor(WHITE);

  pinMode(FLAP_BUTTON, INPUT_PULLUP);
  pinMode(VOL_UP, INPUT_PULLUP);
  pinMode(VOL_DOWN, INPUT_PULLUP);

  // DFPlayer
  dfSerial.begin(9600, SERIAL_8N1, RX2_PIN, TX2_PIN);
  reproductor.begin(dfSerial);
  reproductor.volume(volumen); // Volumen inicial
  reproductor.enableLoopAll();

  randomSeed(analogRead(0));

  bird_y = SCREEN_HEIGHT / 2;
  momentum = -4;

  wall_x[0] = SCREEN_WIDTH;
  wall_y[0] = random(0, SCREEN_HEIGHT - wall_gap);

  wall_x[1] = SCREEN_WIDTH + SCREEN_WIDTH / 2;
  wall_y[1] = random(0, SCREEN_HEIGHT - wall_gap);
}

// ================= LOOP =================
void loop() {
  // ====== JUGANDO ======
  if (game_state == 0) {
    display.clearDisplay();

    // ---- Salto con debounce ----
    if (digitalRead(FLAP_BUTTON) == LOW && flap_ready && millis() - lastFlapTime > flapDebounce) {
      momentum = -4;
      reproductor.play(1); // sonido de salto
      flap_ready = false;
      lastFlapTime = millis();
    }
    if (digitalRead(FLAP_BUTTON) == HIGH) {
      flap_ready = true;
    }

    // ---- Control de volumen ----
    if (digitalRead(VOL_UP) == LOW) {
      volumen++;
      if (volumen > 30) volumen = 30;
      reproductor.volume(volumen);
      Serial.print("Volumen: "); Serial.println(volumen);
      delay(200);
    }
    if (digitalRead(VOL_DOWN) == LOW) {
      volumen--;
      if (volumen < 0) volumen = 0;
      reproductor.volume(volumen);
      Serial.print("Volumen: "); Serial.println(volumen);
      delay(200);
    }

    // ---- Gravedad ----
    momentum += 1;
    bird_y += momentum;
    if (bird_y < 0) bird_y = 0;
    if (bird_y > SCREEN_HEIGHT - SPRITE_HEIGHT) {
      bird_y = SCREEN_HEIGHT - SPRITE_HEIGHT;
      momentum = 0;
    }

    // ---- Dibujar pájaro ----
    display.drawBitmap(
      bird_x, bird_y,
      momentum < 0 ? wing_up_bmp : wing_down_bmp,
      SPRITE_WIDTH, SPRITE_HEIGHT, WHITE
    );

    // ---- Dibujar muros ----
    for (int i = 0; i < 2; i++) {
      display.fillRect(wall_x[i], 0, wall_width, wall_y[i], WHITE);
      display.fillRect(
        wall_x[i],
        wall_y[i] + wall_gap,
        wall_width,
        SCREEN_HEIGHT - wall_y[i] - wall_gap,
        WHITE
      );

      if (wall_x[i] < 0) {
        wall_x[i] = SCREEN_WIDTH;
        wall_y[i] = random(0, SCREEN_HEIGHT - wall_gap);
      }

      // Aumentar puntaje
      if (wall_x[i] == bird_x) {
        score++;
        high_score = max(score, high_score);
      }

      // Colisión
      if (
        bird_x + SPRITE_WIDTH > wall_x[i] &&
        bird_x < wall_x[i] + wall_width &&
        (bird_y < wall_y[i] || bird_y + SPRITE_HEIGHT > wall_y[i] + wall_gap)
      ) {
        if (!gameover_sound_played) {
          reproductor.play(2); // game over
          delay(3000);           // espera para que se escuche antes del audio extra
          reproductor.play(3);  // audio extra
          gameover_sound_played = true;
        }
        game_state = 1;
      }

      wall_x[i] -= 4;
    }

    boldTextAtCenter(0, String(score));
    display.display();
    delay(GAME_SPEED);

  } else {
    // ====== GAME OVER ======
    screenWipe(8);

    // ---- Mostrar pantalla de game over y esperar botón ----
    while (true) {
      display.clearDisplay();
      outlineTextAtCenter(0, "FLAPPY BIRD");
      textAtCenter(24, "GAME OVER");
      textAtCenter(36, String(score));
      boldTextAtCenter(52, "HIGH: " + String(high_score));
      display.display();

      if (digitalRead(FLAP_BUTTON) == LOW) {
        while (digitalRead(FLAP_BUTTON) == LOW) delay(10);
        break;
      }
      delay(50);
    }

    // ---- Reset juego ----
    score = 0;
    bird_y = SCREEN_HEIGHT / 2;
    momentum = -4;
    gameover_sound_played = false;

    wall_x[0] = SCREEN_WIDTH;
    wall_y[0] = random(0, SCREEN_HEIGHT - wall_gap);

    wall_x[1] = SCREEN_WIDTH + SCREEN_WIDTH / 2;
    wall_y[1] = random(0, SCREEN_HEIGHT - wall_gap);

    game_state = 0;
  }
}

// ================= FUNCIONES =================
void screenWipe(int speed) {
  for (int i = 0; i < SCREEN_HEIGHT; i += speed) {
    display.fillRect(0, i, SCREEN_WIDTH, speed, WHITE);
    display.display();
  }
  for (int i = 0; i < SCREEN_HEIGHT; i += speed) {
    display.fillRect(0, i, SCREEN_WIDTH, speed, BLACK);
    display.display();
  }
}

void textAt(int x, int y, String txt) {
  display.setCursor(x, y);
  display.print(txt);
}

void textAtCenter(int y, String txt) {
  int x = SCREEN_WIDTH / 2 - txt.length() * 3;
  textAt(x, y, txt);
}

void outlineTextAtCenter(int y, String txt) {
  int x = SCREEN_WIDTH / 2 - txt.length() * 3;
  textAt(x - 1, y, txt);
  textAt(x + 1, y, txt);
  textAt(x, y - 1, txt);
  textAt(x, y + 1, txt);
  display.setTextColor(BLACK);
  textAt(x, y, txt);
  display.setTextColor(WHITE);
}

void boldTextAtCenter(int y, String txt) {
  int x = SCREEN_WIDTH / 2 - txt.length() * 3;
  textAt(x, y, txt);
  textAt(x + 1, y, txt);
}
