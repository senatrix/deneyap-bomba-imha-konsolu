/*
  Proje: Bomba Imha Konsolu
  Kart: Deneyap Kart 1A

  Oyun uc gorevden olusur:
  1. Joystick ile dort haneli sifreyi girme
  2. Potansiyometre ile hedef degeri ayarlama
  3. 6 eksen veya 9 eksen IMU ile yon komutlarini tamamlama

  IMU bolumunde ivmeolcer ve jiroskop verileri;
  bias kalibrasyonu, dusuk geciren filtre, tamamlayici filtre
  ve hareketli ortalama kullanilarak islenir.

  Not: 9 eksen sensor kullanildiginda manyetometre bu projede
  kullanilmaz. Bu nedenle 6 eksen sensor de yeterlidir.

  OLED ve IMU ayni I2C hattini kullanir:
  SDA = GPIO 4, SCL = GPIO 15
*/

#include <Arduino.h>
#include <Wire.h>
#include <math.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Deneyap_6EksenAtaletselOlcumBirimi.h>

// ==================================================
// OLED AYARLARI
// ==================================================

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define OLED_ADDRESS 0x3D

Adafruit_SSD1306 display(
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &Wire,
  OLED_RESET
);

// ==================================================
// PINLER
// ==================================================

#define JOY_X_PIN A0
#define JOY_Y_PIN A1
#define JOY_SW_PIN D0
#define POT_PIN A2

// ==================================================
// OYUN AYARLARI
// ==================================================

// Toplam oyun suresi: 90 saniye
const unsigned long GAME_DURATION = 90000;

// Yanlis sifre cezası: 5 saniye
const unsigned long WRONG_CODE_PENALTY = 5000;

// OLED yenileme araligi
const unsigned long SCREEN_UPDATE_TIME = 80;

// ==================================================
// POTANSIYOMETRE GOREVI AYARLARI
// ==================================================

const int FREQUENCY_TOLERANCE = 15;
const unsigned long POT_HOLD_DURATION = 2000;

// ==================================================
// IMU YON KOMUTU GOREVI AYARLARI
// ==================================================

/*
  IMU acilari yalnizca ivmeolcerden hesaplanmiyor.
  Jiroskop ve ivmeolcer tamamlayici filtre ile birlestirilir.
  Ardindan kisa bir hareketli ortalama uygulanir.

  Boylece ani sarsintilar daha az etkilerken yon komutlari
  oyunda yeterince hizli algilanir.
*/
const float IMU_TILT_THRESHOLD = 11.0;

// Kartin yeniden merkezde kabul edilecegi aci araligi
const float IMU_CENTER_TOLERANCE = 7.0;

// Komutun tesadufi bir sensor gurultusu olmadigini dogrulama sureleri
const unsigned long IMU_TILT_CONFIRM_DURATION = 250;
const unsigned long IMU_CENTER_CONFIRM_DURATION = 250;

// Tamamlanacak rastgele yon komutu sayisi
const int IMU_COMMAND_COUNT = 3;

// Tamamlayici filtre: jiroskop %98, ivmeolcer %2
const float IMU_COMPLEMENTARY_ALPHA = 0.98;

// Ivmeolcer acilarina uygulanan dusuk geciren filtre katsayisi
const float IMU_ACCEL_SMOOTHING = 0.10;

// Bias kalibrasyonunda alinacak ornek sayisi
const int IMU_CALIBRATION_SAMPLES = 1000;

/*
  Paylastigin calisan kodda 70 ornekli hareketli ortalama vardi.
  Oyunda komutlara daha hizli tepki vermesi icin pencere 25 ornek
  secildi. Daha fazla yumusatma istenirse bu deger artirilabilir.
*/
const int IMU_AVERAGE_WINDOW = 25;

/*
  Fiziksel yonlerden biri ters cikarsa sadece ilgili
  isareti 1 yerine -1 yapabilirsin.

  SAGA/SOLA ters ise: ROLL_DIRECTION_SIGN = -1
  ONE/GERI ters ise: PITCH_DIRECTION_SIGN = -1
*/
const int ROLL_DIRECTION_SIGN = 1;
const int PITCH_DIRECTION_SIGN = 1;

// JOYSTICK AYARLARI
// ==================================================

const int JOY_MOVE_THRESHOLD = 250;
const int JOY_RELEASE_THRESHOLD = 120;
const unsigned long BUTTON_DEBOUNCE_TIME = 50;

// ==================================================
// SENSOR NESNESI
// ==================================================

LSM6DSM AccGyro;

// ==================================================
// JOYSTICK HAREKETLERI
// ==================================================

enum JoystickAction {
  JOY_NONE,
  JOY_LEFT,
  JOY_RIGHT,
  JOY_UP,
  JOY_DOWN,
  JOY_PRESS
};

// ==================================================
// OYUN DURUMLARI
// ==================================================

enum GameState {
  START_SCREEN,
  PASSWORD_ENTRY,
  PASSWORD_SUCCESS,
  POT_STAGE,
  POT_SUCCESS,
  IMU_STAGE,
  FINAL_SUCCESS,
  TIME_OVER,
  IMU_ERROR
};

GameState gameState = START_SCREEN;

// ==================================================
// IMU HEDEF YONLERI
// ==================================================

enum ImuTargetDirection {
  TARGET_RIGHT,
  TARGET_LEFT,
  TARGET_FORWARD,
  TARGET_BACK
};

enum ImuGesturePhase {
  WAIT_FOR_TILT,
  WAIT_FOR_CENTER
};

ImuTargetDirection imuCommandSequence[IMU_COMMAND_COUNT];
int imuCommandIndex = 0;
ImuGesturePhase imuGesturePhase = WAIT_FOR_TILT;

// ==================================================
// SIFRE DEGISKENLERI
// ==================================================

int enteredCode[4] = {0, 0, 0, 0};
int targetCode[4] = {0, 0, 0, 0};
int selectedDigit = 0;

// ==================================================
// POTANSIYOMETRE DEGISKENLERI
// ==================================================

int targetFrequency = 500;
int filteredPotRaw = 0;
int currentFrequency = 100;

bool potHoldActive = false;
unsigned long potHoldStartTime = 0;

// ==================================================
// IMU DEGISKENLERI
// ==================================================

bool imuAvailable = false;

// Ham sensor verileri
float accelX = 0.0;
float accelY = 0.0;
float accelZ = 0.0;
float gyroX = 0.0;
float gyroY = 0.0;
float gyroZ = 0.0;

// Kalibrasyonda hesaplanan sensor bias degerleri
float accelXOffset = 0.0;
float accelYOffset = 0.0;
float accelZOffset = 0.0;
float gyroXOffset = 0.0;
float gyroYOffset = 0.0;
float gyroZOffset = 0.0;

// Ivmeolcerden hesaplanan ve yumusatilan acilar
float accelAngleX = 0.0;
float accelAngleY = 0.0;

// Tamamlayici filtreden cikan acilar
float imuPitch = 0.0;
float imuRoll = 0.0;

// Yon kontrolunde kullanilan hareketli ortalama sonuclari
float filteredRoll = 0.0;
float filteredPitch = 0.0;

float pitchValues[IMU_AVERAGE_WINDOW] = {0};
float rollValues[IMU_AVERAGE_WINDOW] = {0};
float pitchSum = 0.0;
float rollSum = 0.0;
int imuAverageIndex = 0;

unsigned long imuPreviousTime = 0;

bool imuPhaseTimerActive = false;
unsigned long imuPhaseTimerStart = 0;

// ZAMAN DEGISKENLERI
// ==================================================

unsigned long gameStartTime = 0;
unsigned long penaltyTime = 0;
unsigned long lastScreenUpdateTime = 0;

// ==================================================
// JOYSTICK KALIBRASYON DEGISKENLERI
// ==================================================

int joystickCenterX = 512;
int joystickCenterY = 512;
bool joystickReady = true;

// ==================================================
// JOYSTICK BUTON DEGISKENLERI
// ==================================================

int buttonIdleState = HIGH;
int lastButtonReading = HIGH;
int stableButtonState = HIGH;
unsigned long lastButtonChangeTime = 0;

// ==================================================
// FONKSIYON BILDIRIMLERI
// ==================================================

void calibrateJoystick();
bool isI2CDevicePresent(byte address);

void readImuSensors();
void calibrateImuSensors();
void resetImuFilter();
void updateFilteredImuAngles();
void generateImuSequence();

bool isCurrentImuCommandReached();
bool isImuCentered();
const char *getImuDirectionLabel(ImuTargetDirection direction);

void startGame();
void startPotStage();
void startImuStage();

void generateTargetCode();
void resetEnteredCode();

void updatePasswordGame();
void updatePotStage();
void updateImuStage();
void handlePasswordAction(JoystickAction action);

bool isEnteredCodeCorrect();
bool checkTimeOver();
unsigned long getRemainingTime();

JoystickAction readJoystick();
bool readJoystickButton();

void drawCenteredText(const String &text, int16_t y, uint8_t textSize);

void showStartScreen();
void showMemoryScreen(int remainingSeconds);
void drawPasswordScreen(unsigned long remainingTime);
void showWrongCodeScreen();
void showPasswordSuccessScreen(unsigned long remainingTime);
void drawPotScreen(
  unsigned long remainingTime,
  int frequency,
  int holdProgress,
  bool inTargetRange
);
void showPotSuccessScreen(unsigned long remainingTime);
void showImuCalibrationScreen(int remainingSeconds);
void showImuCalibrationProgress(int progress);
void drawImuScreen(
  unsigned long remainingTime,
  int phaseProgress
);
void showFinalSuccessScreen(unsigned long remainingTime);
void showTimeOverScreen();
void showImuErrorScreen();

// ==================================================
// SETUP
// ==================================================

void setup() {
  Serial.begin(115200);
  delay(500);

  // OLED ve IMU ayni I2C hattini kullanir.
  // SDA = GPIO 4, SCL = GPIO 15
  Wire.begin(4, 15);

  // Analog okumalar 0-1023 araliginda olsun.
  analogReadResolution(10);

  pinMode(JOY_X_PIN, INPUT);
  pinMode(JOY_Y_PIN, INPUT);
  pinMode(JOY_SW_PIN, INPUT_PULLUP);
  pinMode(POT_PIN, INPUT);

  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
    Serial.println("OLED baslatilamadi!");

    while (true) {
      delay(100);
    }
  }

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextWrap(false);

  drawCenteredText("JOYSTICK'I", 15, 1);
  drawCenteredText("ORTADA TUT", 29, 1);
  drawCenteredText("KALIBRASYON...", 45, 1);
  display.display();

  calibrateJoystick();

  buttonIdleState = digitalRead(JOY_SW_PIN);
  lastButtonReading = buttonIdleState;
  stableButtonState = buttonIdleState;

  imuAvailable = isI2CDevicePresent(0x6B);

  if (imuAvailable) {
    AccGyro.begin(0x6B);
    Serial.println("IMU bulundu: 0x6B");
  } else {
    Serial.println("IMU bulunamadi: 0x6B");
  }

  randomSeed(micros());

  showStartScreen();
}

// ==================================================
// LOOP
// ==================================================

void loop() {
  JoystickAction action = readJoystick();

  switch (gameState) {

    case START_SCREEN:
      if (action == JOY_PRESS) {
        startGame();
      }
      break;

    case PASSWORD_ENTRY:
      if (!checkTimeOver()) {
        updatePasswordGame();

        if (action != JOY_NONE) {
          handlePasswordAction(action);
        }
      }
      break;

    case PASSWORD_SUCCESS:
      if (!checkTimeOver() && action == JOY_PRESS) {
        startPotStage();
      }
      break;

    case POT_STAGE:
      if (!checkTimeOver()) {
        updatePotStage();
      }
      break;

    case POT_SUCCESS:
      if (!checkTimeOver() && action == JOY_PRESS) {
        startImuStage();
      }
      break;

    case IMU_STAGE:
      if (!checkTimeOver()) {
        updateImuStage();
      }
      break;

    case FINAL_SUCCESS:
    case TIME_OVER:
    case IMU_ERROR:
      if (action == JOY_PRESS) {
        gameState = START_SCREEN;
        showStartScreen();
      }
      break;
  }

  delay(10);
}

// ==================================================
// OYUNU BASLAT
// ==================================================

void startGame() {
  generateTargetCode();
  resetEnteredCode();

  selectedDigit = 0;
  penaltyTime = 0;

  // Kod uc saniye gosterilir.
  for (int i = 3; i >= 1; i--) {
    showMemoryScreen(i);
    delay(1000);
  }

  gameStartTime = millis();
  lastScreenUpdateTime = 0;

  gameState = PASSWORD_ENTRY;

  drawPasswordScreen(GAME_DURATION);
}

// ==================================================
// POTANSIYOMETRE GOREVINI BASLAT
// ==================================================

void startPotStage() {
  targetFrequency = random(250, 851);

  filteredPotRaw = analogRead(POT_PIN);

  currentFrequency = map(
    filteredPotRaw,
    0,
    1023,
    100,
    999
  );

  potHoldActive = false;
  potHoldStartTime = 0;
  lastScreenUpdateTime = 0;

  gameState = POT_STAGE;

  drawPotScreen(
    getRemainingTime(),
    currentFrequency,
    0,
    false
  );
}

// ==================================================
// IMU GOREVINI BASLAT
// ==================================================

void startImuStage() {
  if (!imuAvailable) {
    gameState = IMU_ERROR;
    showImuErrorScreen();
    return;
  }

  /*
    Kalibrasyon boyunca oyuncunun suresi azalmasin.
    Uc saniyelik hazirlik ve bias olcumu tamamlandiktan sonra
    oyun sayaci kaldigi yerden devam eder.
  */
  unsigned long calibrationPauseStart = millis();

  for (int i = 3; i >= 1; i--) {
    showImuCalibrationScreen(i);
    delay(1000);
  }

  calibrateImuSensors();
  resetImuFilter();

  gameStartTime += millis() - calibrationPauseStart;

  generateImuSequence();

  imuCommandIndex = 0;
  imuGesturePhase = WAIT_FOR_TILT;
  imuPhaseTimerActive = false;
  imuPhaseTimerStart = 0;
  lastScreenUpdateTime = 0;

  gameState = IMU_STAGE;

  drawImuScreen(
    getRemainingTime(),
    0
  );
}

// RASTGELE SIFRE OLUSTUR
// ==================================================

void generateTargetCode() {
  targetCode[0] = random(1, 10);

  for (int i = 1; i < 4; i++) {
    targetCode[i] = random(0, 10);
  }

  Serial.print("Gizli kod: ");

  for (int i = 0; i < 4; i++) {
    Serial.print(targetCode[i]);
  }

  Serial.println();
}

// ==================================================
// GIRILEN SIFREYI SIFIRLA
// ==================================================

void resetEnteredCode() {
  for (int i = 0; i < 4; i++) {
    enteredCode[i] = 0;
  }
}

// ==================================================
// KALAN SURE
// ==================================================

unsigned long getRemainingTime() {
  unsigned long elapsedTime =
    (millis() - gameStartTime) + penaltyTime;

  if (elapsedTime >= GAME_DURATION) {
    return 0;
  }

  return GAME_DURATION - elapsedTime;
}

// ==================================================
// SURE KONTROLU
// ==================================================

bool checkTimeOver() {
  if (getRemainingTime() == 0) {
    gameState = TIME_OVER;
    showTimeOverScreen();
    return true;
  }

  return false;
}

// ==================================================
// SIFRE GOREVINI GUNCELLE
// ==================================================

void updatePasswordGame() {
  unsigned long currentTime = millis();

  if (
    currentTime - lastScreenUpdateTime
    >= SCREEN_UPDATE_TIME
  ) {
    lastScreenUpdateTime = currentTime;
    drawPasswordScreen(getRemainingTime());
  }
}

// ==================================================
// POTANSIYOMETRE GOREVINI GUNCELLE
// ==================================================

void updatePotStage() {
  unsigned long currentTime = millis();

  int rawValue = analogRead(POT_PIN);

  // Basit alcak geciren filtre
  filteredPotRaw =
    ((filteredPotRaw * 4) + rawValue) / 5;

  currentFrequency = map(
    filteredPotRaw,
    0,
    1023,
    100,
    999
  );

  bool inTargetRange =
    abs(currentFrequency - targetFrequency)
    <= FREQUENCY_TOLERANCE;

  int holdProgress = 0;

  if (inTargetRange) {
    if (!potHoldActive) {
      potHoldActive = true;
      potHoldStartTime = currentTime;
    }

    unsigned long holdElapsed =
      currentTime - potHoldStartTime;

    holdProgress = constrain(
      (int)map(
        holdElapsed,
        0,
        POT_HOLD_DURATION,
        0,
        100
      ),
      0,
      100
    );

    if (holdElapsed >= POT_HOLD_DURATION) {
      gameState = POT_SUCCESS;
      showPotSuccessScreen(getRemainingTime());
      return;
    }
  } else {
    potHoldActive = false;
    potHoldStartTime = 0;
  }

  if (
    currentTime - lastScreenUpdateTime
    >= SCREEN_UPDATE_TIME
  ) {
    lastScreenUpdateTime = currentTime;

    drawPotScreen(
      getRemainingTime(),
      currentFrequency,
      holdProgress,
      inTargetRange
    );
  }
}

// ==================================================
// IMU YON KOMUTU GOREVINI GUNCELLE
// ==================================================

void updateImuStage() {
  unsigned long currentTime = millis();

  /*
    Paylastigin calisan IMU kodundaki yontem burada kullanilir:
    sensor biaslari cikarilir, ivmeolcer acilari yumusatilir,
    jiroskopla tamamlayici filtre uygulanir ve son degerler
    hareketli ortalamadan gecirilir.
  */
  updateFilteredImuAngles();

  bool phaseCondition = false;
  unsigned long requiredDuration = 0;

  if (imuGesturePhase == WAIT_FOR_TILT) {
    phaseCondition = isCurrentImuCommandReached();
    requiredDuration = IMU_TILT_CONFIRM_DURATION;
  } else {
    phaseCondition = isImuCentered();
    requiredDuration = IMU_CENTER_CONFIRM_DURATION;
  }

  int phaseProgress = 0;

  if (phaseCondition) {
    if (!imuPhaseTimerActive) {
      imuPhaseTimerActive = true;
      imuPhaseTimerStart = currentTime;
    }

    unsigned long phaseElapsed =
      currentTime - imuPhaseTimerStart;

    phaseProgress = constrain(
      (int)map(
        phaseElapsed,
        0,
        requiredDuration,
        0,
        100
      ),
      0,
      100
    );

    if (phaseElapsed >= requiredDuration) {
      imuPhaseTimerActive = false;
      imuPhaseTimerStart = 0;

      if (imuGesturePhase == WAIT_FOR_TILT) {
        // Dogru yone egme algilandi; simdi merkeze donulmeli.
        imuGesturePhase = WAIT_FOR_CENTER;
      } else {
        // Merkeze donuldu; bir komut tamamlandi.
        imuCommandIndex++;

        if (imuCommandIndex >= IMU_COMMAND_COUNT) {
          gameState = FINAL_SUCCESS;
          showFinalSuccessScreen(getRemainingTime());
          return;
        }

        imuGesturePhase = WAIT_FOR_TILT;
      }
    }
  } else {
    imuPhaseTimerActive = false;
    imuPhaseTimerStart = 0;
  }

  if (
    currentTime - lastScreenUpdateTime
    >= SCREEN_UPDATE_TIME
  ) {
    lastScreenUpdateTime = currentTime;

    drawImuScreen(
      getRemainingTime(),
      phaseProgress
    );
  }
}

// SIFRE GOREVI JOYSTICK ISLEMLERI
// ==================================================

void handlePasswordAction(JoystickAction action) {
  switch (action) {

    case JOY_LEFT:
      selectedDigit--;

      if (selectedDigit < 0) {
        selectedDigit = 3;
      }
      break;

    case JOY_RIGHT:
      selectedDigit++;

      if (selectedDigit > 3) {
        selectedDigit = 0;
      }
      break;

    case JOY_UP:
      enteredCode[selectedDigit]++;

      if (enteredCode[selectedDigit] > 9) {
        enteredCode[selectedDigit] = 0;
      }
      break;

    case JOY_DOWN:
      enteredCode[selectedDigit]--;

      if (enteredCode[selectedDigit] < 0) {
        enteredCode[selectedDigit] = 9;
      }
      break;

    case JOY_PRESS:
      if (isEnteredCodeCorrect()) {
        gameState = PASSWORD_SUCCESS;
        showPasswordSuccessScreen(getRemainingTime());
      } else {
        penaltyTime += WRONG_CODE_PENALTY;

        showWrongCodeScreen();
        delay(800);

        resetEnteredCode();
        selectedDigit = 0;
      }
      break;

    case JOY_NONE:
      break;
  }
}

// ==================================================
// SIFRE KONTROLU
// ==================================================

bool isEnteredCodeCorrect() {
  for (int i = 0; i < 4; i++) {
    if (enteredCode[i] != targetCode[i]) {
      return false;
    }
  }

  return true;
}

// ==================================================
// IMU SENSOR VERILERINI OKU
// ==================================================

void readImuSensors() {
  accelX =
    AccGyro.readFloatAccelX() - accelXOffset;

  accelY =
    AccGyro.readFloatAccelY() - accelYOffset;

  accelZ =
    AccGyro.readFloatAccelZ() - accelZOffset;

  gyroX =
    AccGyro.readFloatGyroX() - gyroXOffset;

  gyroY =
    AccGyro.readFloatGyroY() - gyroYOffset;

  gyroZ =
    AccGyro.readFloatGyroZ() - gyroZOffset;
}

// ==================================================
// IMU IVMEOLCER VE JIROSKOP BIAS KALIBRASYONU
// ==================================================

void calibrateImuSensors() {
  float axTotal = 0.0;
  float ayTotal = 0.0;
  float azTotal = 0.0;
  float gxTotal = 0.0;
  float gyTotal = 0.0;
  float gzTotal = 0.0;

  for (int i = 0; i < IMU_CALIBRATION_SAMPLES; i++) {
    axTotal += AccGyro.readFloatAccelX();
    ayTotal += AccGyro.readFloatAccelY();
    azTotal += AccGyro.readFloatAccelZ();

    gxTotal += AccGyro.readFloatGyroX();
    gyTotal += AccGyro.readFloatGyroY();
    gzTotal += AccGyro.readFloatGyroZ();

    if (i % 20 == 0) {
      int progress = map(
        i,
        0,
        IMU_CALIBRATION_SAMPLES,
        0,
        100
      );

      showImuCalibrationProgress(progress);
    }

    delay(5);
  }

  accelXOffset =
    axTotal / IMU_CALIBRATION_SAMPLES;

  accelYOffset =
    ayTotal / IMU_CALIBRATION_SAMPLES;

  /*
    Kart duzken Z ekseninde yercekimi yaklasik 1 g'dir.
    Bu nedenle ortalamadan 1 g cikarilarak yalnizca bias tutulur.
  */
  accelZOffset =
    (azTotal / IMU_CALIBRATION_SAMPLES) - 1.0;

  gyroXOffset =
    gxTotal / IMU_CALIBRATION_SAMPLES;

  gyroYOffset =
    gyTotal / IMU_CALIBRATION_SAMPLES;

  gyroZOffset =
    gzTotal / IMU_CALIBRATION_SAMPLES;

  showImuCalibrationProgress(100);
  delay(200);

  Serial.println("IMU kalibrasyonu tamamlandi.");

  Serial.print("Accel offset X/Y/Z: ");
  Serial.print(accelXOffset, 4);
  Serial.print(", ");
  Serial.print(accelYOffset, 4);
  Serial.print(", ");
  Serial.println(accelZOffset, 4);

  Serial.print("Gyro offset X/Y/Z: ");
  Serial.print(gyroXOffset, 4);
  Serial.print(", ");
  Serial.print(gyroYOffset, 4);
  Serial.print(", ");
  Serial.println(gyroZOffset, 4);
}

// ==================================================
// IMU FILTRESINI BASLANGIC DEGERLERIYLE HAZIRLA
// ==================================================

void resetImuFilter() {
  readImuSensors();

  float accAngleXRaw =
    atan2(
      accelY,
      sqrt(
        (accelX * accelX)
        + (accelZ * accelZ)
      )
    )
    * 180.0 / PI;

  float accAngleYRaw =
    atan2(
      -accelX,
      sqrt(
        (accelY * accelY)
        + (accelZ * accelZ)
      )
    )
    * 180.0 / PI;

  accelAngleX = accAngleXRaw;
  accelAngleY = accAngleYRaw;

  imuPitch = accelAngleX;
  imuRoll = accelAngleY;

  pitchSum = 0.0;
  rollSum = 0.0;
  imuAverageIndex = 0;

  /*
    Dizi sifirlarla baslatilirsa ilk saniyelerde acilar gereksiz
    sekilde kucuk gorunur. Bu nedenle tum pencere ilk gercek
    olcumle doldurulur.
  */
  for (int i = 0; i < IMU_AVERAGE_WINDOW; i++) {
    pitchValues[i] = imuPitch;
    rollValues[i] = imuRoll;
    pitchSum += imuPitch;
    rollSum += imuRoll;
  }

  filteredPitch = imuPitch;
  filteredRoll = imuRoll;
  imuPreviousTime = millis();
}

// ==================================================
// TAMAMLAYICI FILTRE VE HAREKETLI ORTALAMA
// ==================================================

void updateFilteredImuAngles() {
  readImuSensors();

  unsigned long currentTime = millis();

  float elapsedTime =
    (currentTime - imuPreviousTime) / 1000.0;

  imuPreviousTime = currentTime;

  /*
    Ilk okumada veya beklenmedik uzun bir duraklamada filtreye
    cok buyuk zaman farki girmesini engelle.
  */
  if (elapsedTime <= 0.0 || elapsedTime > 0.20) {
    elapsedTime = 0.01;
  }

  float accAngleXRaw =
    atan2(
      accelY,
      sqrt(
        (accelX * accelX)
        + (accelZ * accelZ)
      )
    )
    * 180.0 / PI;

  float accAngleYRaw =
    atan2(
      -accelX,
      sqrt(
        (accelY * accelY)
        + (accelZ * accelZ)
      )
    )
    * 180.0 / PI;

  // Ivmeolcer acilarindaki ani degisimleri yumusat.
  accelAngleX =
    accelAngleX * (1.0 - IMU_ACCEL_SMOOTHING)
    + accAngleXRaw * IMU_ACCEL_SMOOTHING;

  accelAngleY =
    accelAngleY * (1.0 - IMU_ACCEL_SMOOTHING)
    + accAngleYRaw * IMU_ACCEL_SMOOTHING;

  /*
    Jiroskop hizli hareketlere iyi tepki verir fakat zamanla kayar.
    Ivmeolcer uzun vadede yercekimini referans alir fakat sarsintidan
    etkilenir. Tamamlayici filtre iki sensorun guclu yanlarini birlestirir.
  */
  imuPitch =
    IMU_COMPLEMENTARY_ALPHA
    * (imuPitch + gyroX * elapsedTime)
    + (1.0 - IMU_COMPLEMENTARY_ALPHA)
    * accelAngleX;

  imuRoll =
    IMU_COMPLEMENTARY_ALPHA
    * (imuRoll + gyroY * elapsedTime)
    + (1.0 - IMU_COMPLEMENTARY_ALPHA)
    * accelAngleY;

  // En eski degeri toplamdan cikar.
  pitchSum -= pitchValues[imuAverageIndex];
  rollSum -= rollValues[imuAverageIndex];

  // Yeni degeri pencereye ekle.
  pitchValues[imuAverageIndex] = imuPitch;
  rollValues[imuAverageIndex] = imuRoll;

  pitchSum += imuPitch;
  rollSum += imuRoll;

  imuAverageIndex =
    (imuAverageIndex + 1) % IMU_AVERAGE_WINDOW;

  filteredPitch =
    pitchSum / IMU_AVERAGE_WINDOW;

  filteredRoll =
    rollSum / IMU_AVERAGE_WINDOW;
}

// IMU ICIN RASTGELE YON DIZISI OLUSTUR
// ==================================================

void generateImuSequence() {
  for (int i = 0; i < IMU_COMMAND_COUNT; i++) {
    int newDirection;

    do {
      newDirection = random(0, 4);
    } while (
      i > 0
      && newDirection == (int)imuCommandSequence[i - 1]
    );

    imuCommandSequence[i] =
      (ImuTargetDirection)newDirection;
  }

  Serial.print("IMU komutlari: ");

  for (int i = 0; i < IMU_COMMAND_COUNT; i++) {
    Serial.print(
      getImuDirectionLabel(imuCommandSequence[i])
    );

    if (i < IMU_COMMAND_COUNT - 1) {
      Serial.print(" -> ");
    }
  }

  Serial.println();
}

// ==================================================
// IMU KOMUT KONTROLLERI
// ==================================================

bool isCurrentImuCommandReached() {
  float signedRoll =
    filteredRoll * ROLL_DIRECTION_SIGN;

  float signedPitch =
    filteredPitch * PITCH_DIRECTION_SIGN;

  ImuTargetDirection direction =
    imuCommandSequence[imuCommandIndex];

  switch (direction) {

    case TARGET_RIGHT:
      return signedRoll >= IMU_TILT_THRESHOLD;

    case TARGET_LEFT:
      return signedRoll <= -IMU_TILT_THRESHOLD;

    case TARGET_FORWARD:
      return signedPitch >= IMU_TILT_THRESHOLD;

    case TARGET_BACK:
      return signedPitch <= -IMU_TILT_THRESHOLD;
  }

  return false;
}

bool isImuCentered() {
  float signedRoll =
    filteredRoll * ROLL_DIRECTION_SIGN;

  float signedPitch =
    filteredPitch * PITCH_DIRECTION_SIGN;

  return
    abs(signedRoll) <= IMU_CENTER_TOLERANCE
    &&
    abs(signedPitch) <= IMU_CENTER_TOLERANCE;
}

const char *getImuDirectionLabel(
  ImuTargetDirection direction
) {
  switch (direction) {

    case TARGET_RIGHT:
      return "SAGA EG";

    case TARGET_LEFT:
      return "SOLA EG";

    case TARGET_FORWARD:
      return "ONE EG";

    case TARGET_BACK:
      return "GERI EG";
  }

  return "";
}

// ==================================================
// I2C CIHAZ KONTROLU
// ==================================================

bool isI2CDevicePresent(byte address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

// ==================================================
// ORTALANMIS YAZI YARDIMCISI
// ==================================================

void drawCenteredText(
  const String &text,
  int16_t y,
  uint8_t textSize
) {
  int16_t x1 = 0;
  int16_t y1 = 0;
  uint16_t width = 0;
  uint16_t height = 0;

  display.setTextSize(textSize);

  display.getTextBounds(
    text.c_str(),
    0,
    y,
    &x1,
    &y1,
    &width,
    &height
  );

  int16_t x =
    (SCREEN_WIDTH - (int16_t)width) / 2;

  if (x < 0) {
    x = 0;
  }

  display.setCursor(x, y);
  display.print(text);
}

// ==================================================
// BASLANGIC EKRANI
// ==================================================

void showStartScreen() {
  display.clearDisplay();

  // Iki satir da ayni buyuklukte.
  drawCenteredText("BOMBA IMHA", 4, 2);
  drawCenteredText("KONSOLU", 23, 2);

  display.drawRect(
    7,
    44,
    114,
    20,
    SSD1306_WHITE
  );

  drawCenteredText("ORTAYA BAS: BASLA", 50, 1);

  display.display();
}

// ==================================================
// KODU EZBERLEME EKRANI
// ==================================================

void showMemoryScreen(int remainingSeconds) {
  display.clearDisplay();

  drawCenteredText("KODU EZBERLE", 2, 1);

  display.drawLine(
    8,
    13,
    119,
    13,
    SSD1306_WHITE
  );

  String codeText = "";

  for (int i = 0; i < 4; i++) {
    codeText += String(targetCode[i]);
  }

  // Kod artik ekranda tam ortalanir.
  drawCenteredText(codeText, 18, 3);

  String closeText = "KAPANIS: ";
  closeText += String(remainingSeconds);

  drawCenteredText(closeText, 52, 1);

  display.display();
}

// ==================================================
// SIFRE GIRIS EKRANI
// ==================================================

void drawPasswordScreen(unsigned long remainingTime) {
  display.clearDisplay();

  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("SIFRE 1/3");

  int remainingSeconds =
    (remainingTime + 999) / 1000;

  display.setCursor(96, 0);
  display.print(remainingSeconds);
  display.print("s");

  display.drawLine(
    0,
    9,
    127,
    9,
    SSD1306_WHITE
  );

  display.setTextSize(3);

  for (int i = 0; i < 4; i++) {
    int digitX = 14 + (i * 27);

    display.setCursor(digitX, 11);
    display.print(enteredCode[i]);

    if (i == selectedDigit) {
      display.drawLine(
        digitX,
        36,
        digitX + 17,
        36,
        SSD1306_WHITE
      );
    }
  }

  display.setTextSize(1);

  display.setCursor(8, 39);
  display.println("SAG-SOL: KONUM");

  display.setCursor(8, 47);
  display.println("YUK-ASG: DEGER");

  display.setCursor(8, 55);
  display.println("ORTAYA BAS: ONAY");

  display.display();
}

// ==================================================
// YANLIS SIFRE EKRANI
// ==================================================

void showWrongCodeScreen() {
  display.clearDisplay();

  drawCenteredText("YANLIS KOD", 7, 2);

  display.drawLine(
    8,
    30,
    119,
    30,
    SSD1306_WHITE
  );

  drawCenteredText("-5 SANIYE", 39, 2);

  display.display();
}

// ==================================================
// 1. GOREV BASARI EKRANI
// ==================================================

void showPasswordSuccessScreen(
  unsigned long remainingTime
) {
  display.clearDisplay();

  drawCenteredText(
    "1. GOREV TAMAMLANDI",
    1,
    1
  );

  display.drawLine(
    7,
    11,
    120,
    11,
    SSD1306_WHITE
  );

  drawCenteredText("SIFRE", 14, 2);
  drawCenteredText("COZULDU!", 30, 2);

  String timeText = "KALAN: ";
  timeText += String(remainingTime / 1000);
  timeText += " SN";

  drawCenteredText(timeText, 47, 1);
  drawCenteredText("ORTAYA BAS: DEVAM", 56, 1);

  display.display();
}

// ==================================================
// POTANSIYOMETRE EKRANI
// ==================================================

void drawPotScreen(
  unsigned long remainingTime,
  int frequency,
  int holdProgress,
  bool inTargetRange
) {
  display.clearDisplay();

  display.setTextSize(1);

  display.setCursor(0, 0);
  display.print("FREKANS 2/3");

  int remainingSeconds =
    (remainingTime + 999) / 1000;

  display.setCursor(96, 0);
  display.print(remainingSeconds);
  display.print("s");

  display.drawLine(
    0,
    9,
    127,
    9,
    SSD1306_WHITE
  );

  display.setCursor(4, 14);
  display.print("HEDEF: ");
  display.print(targetFrequency);
  display.print(" Hz");

  display.setCursor(4, 24);
  display.print("AYAR : ");
  display.print(frequency);
  display.print(" Hz");

  display.setCursor(4, 35);

  if (inTargetRange) {
    display.print("SABIT TUT!");
  } else {
    display.print("HEDEFE YAKLAS");
  }

  display.drawRect(
    9,
    46,
    110,
    9,
    SSD1306_WHITE
  );

  int progressWidth = constrain(
    (int)map(
      holdProgress,
      0,
      100,
      0,
      106
    ),
    0,
    106
  );

  display.fillRect(
    11,
    48,
    progressWidth,
    5,
    SSD1306_WHITE
  );

  drawCenteredText("HEDEFTE 2 SN TUT", 57, 1);

  display.display();
}

// ==================================================
// 2. GOREV BASARI EKRANI
// ==================================================

void showPotSuccessScreen(
  unsigned long remainingTime
) {
  display.clearDisplay();

  drawCenteredText(
    "2. GOREV TAMAMLANDI",
    1,
    1
  );

  display.drawLine(
    7,
    11,
    120,
    11,
    SSD1306_WHITE
  );

  drawCenteredText("FREKANS", 14, 2);
  drawCenteredText("AYARLANDI", 30, 2);

  String timeText = "KALAN: ";
  timeText += String(remainingTime / 1000);
  timeText += " SN";

  drawCenteredText(timeText, 47, 1);
  drawCenteredText("ORTAYA BAS: DEVAM", 56, 1);

  display.display();
}

// ==================================================
// IMU KALIBRASYON EKRANI
// ==================================================

void showImuCalibrationScreen(
  int remainingSeconds
) {
  display.clearDisplay();

  drawCenteredText("KARTI DUZ BIRAK", 7, 1);
  drawCenteredText("KALIBRASYON", 21, 1);
  drawCenteredText(String(remainingSeconds), 36, 3);

  display.display();
}

// ==================================================

// ==================================================
// IMU BIAS OLCUMU ILERLEME EKRANI
// ==================================================

void showImuCalibrationProgress(int progress) {
  display.clearDisplay();

  drawCenteredText("HAREKET ETTIRME", 7, 1);
  drawCenteredText("IMU OLCULUYOR", 21, 1);

  display.drawRect(
    9,
    40,
    110,
    10,
    SSD1306_WHITE
  );

  int progressWidth = constrain(
    (int)map(
      progress,
      0,
      100,
      0,
      106
    ),
    0,
    106
  );

  display.fillRect(
    11,
    42,
    progressWidth,
    6,
    SSD1306_WHITE
  );

  String progressText = String(progress);
  progressText += "%";

  drawCenteredText(progressText, 54, 1);
  display.display();
}

// IMU YON KOMUTU EKRANI
// ==================================================

void drawImuScreen(
  unsigned long remainingTime,
  int phaseProgress
) {
  display.clearDisplay();

  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("YON 3/3");

  int remainingSeconds =
    (remainingTime + 999) / 1000;

  display.setCursor(96, 0);
  display.print(remainingSeconds);
  display.print("s");

  display.drawLine(
    0,
    9,
    127,
    9,
    SSD1306_WHITE
  );

  String commandCountText = "KOMUT ";
  commandCountText += String(imuCommandIndex + 1);
  commandCountText += "/";
  commandCountText += String(IMU_COMMAND_COUNT);

  drawCenteredText(commandCountText, 13, 1);

  if (imuGesturePhase == WAIT_FOR_TILT) {
    drawCenteredText(
      getImuDirectionLabel(
        imuCommandSequence[imuCommandIndex]
      ),
      24,
      2
    );

    drawCenteredText("KARTI YATIR", 42, 1);
  } else {
    drawCenteredText("ALGILANDI!", 24, 2);
    drawCenteredText("MERKEZE DON", 42, 1);
  }

  // Uc komutun her biri iki adimdan olusur:
  // yone egme + merkeze donme.
  int completedHalfSteps = imuCommandIndex * 2;

  if (imuGesturePhase == WAIT_FOR_CENTER) {
    completedHalfSteps++;
  }

  int totalHalfSteps = IMU_COMMAND_COUNT * 2;

  int overallProgress = map(
    completedHalfSteps,
    0,
    totalHalfSteps,
    0,
    100
  );

  // O anki kisa algilama ilerlemesini de az miktarda ekle.
  overallProgress +=
    phaseProgress / totalHalfSteps;

  overallProgress =
    constrain(overallProgress, 0, 100);

  display.drawRect(
    9,
    51,
    110,
    9,
    SSD1306_WHITE
  );

  int progressWidth = constrain(
    (int)map(
      overallProgress,
      0,
      100,
      0,
      106
    ),
    0,
    106
  );

  display.fillRect(
    11,
    53,
    progressWidth,
    5,
    SSD1306_WHITE
  );

  display.display();
}

// ==================================================
// FINAL BASARI EKRANI
// ==================================================

void showFinalSuccessScreen(
  unsigned long remainingTime
) {
  // Her 0,1 saniyelik kalan sure 1 puandir.
  // Maksimum skor 900'dur.
  int score = remainingTime / 100;

  int remainingSeconds =
    remainingTime / 1000;

  display.clearDisplay();

  drawCenteredText(
    "3. GOREV TAMAMLANDI",
    1,
    1
  );

  display.drawLine(
    5,
    11,
    122,
    11,
    SSD1306_WHITE
  );

  drawCenteredText("BOMBA IMHA", 14, 2);
  drawCenteredText("EDILDI!", 30, 2);

  display.setTextSize(1);

  display.setCursor(0, 55);
  display.print("SKOR:");
  display.print(score);

  display.setCursor(72, 55);
  display.print("KALAN:");
  display.print(remainingSeconds);
  display.print("s");

  display.display();

  Serial.print("Oyun tamamlandi. Skor: ");
  Serial.println(score);

  Serial.print("Kalan sure: ");
  Serial.print(remainingSeconds);
  Serial.println(" saniye");
}

// SURE DOLDU EKRANI
// ==================================================

void showTimeOverScreen() {
  display.clearDisplay();

  drawCenteredText("SURE DOLDU", 5, 2);

  display.drawLine(
    5,
    29,
    122,
    29,
    SSD1306_WHITE
  );

  drawCenteredText("SISTEM KILITLENDI", 36, 1);
  drawCenteredText("ORTAYA BAS: YENILE", 53, 1);

  display.display();
}

// ==================================================
// IMU HATA EKRANI
// ==================================================

void showImuErrorScreen() {
  display.clearDisplay();

  drawCenteredText("IMU YOK!", 5, 2);

  display.drawLine(
    5,
    29,
    122,
    29,
    SSD1306_WHITE
  );

  drawCenteredText("0x6B BULUNAMADI", 35, 1);
  drawCenteredText("ORTAYA BAS: YENILE", 53, 1);

  display.display();
}

// ==================================================
// JOYSTICK KALIBRASYONU
// ==================================================

void calibrateJoystick() {
  long totalX = 0;
  long totalY = 0;

  const int sampleCount = 100;

  for (int i = 0; i < sampleCount; i++) {
    totalX += analogRead(JOY_X_PIN);
    totalY += analogRead(JOY_Y_PIN);
    delay(10);
  }

  joystickCenterX = totalX / sampleCount;
  joystickCenterY = totalY / sampleCount;
}

// ==================================================
// JOYSTICK OKUMA
// ==================================================

JoystickAction readJoystick() {
  if (readJoystickButton()) {
    return JOY_PRESS;
  }

  int xValue = analogRead(JOY_X_PIN);
  int yValue = analogRead(JOY_Y_PIN);

  if (!joystickReady) {
    bool xIsCentered =
      abs(xValue - joystickCenterX)
      < JOY_RELEASE_THRESHOLD;

    bool yIsCentered =
      abs(yValue - joystickCenterY)
      < JOY_RELEASE_THRESHOLD;

    if (xIsCentered && yIsCentered) {
      joystickReady = true;
    }

    return JOY_NONE;
  }

  // Saga
  if (
    yValue
    < joystickCenterY - JOY_MOVE_THRESHOLD
  ) {
    joystickReady = false;
    return JOY_RIGHT;
  }

  // Sola
  if (
    yValue
    > joystickCenterY + JOY_MOVE_THRESHOLD
  ) {
    joystickReady = false;
    return JOY_LEFT;
  }

  // Yukari
  if (
    xValue
    > joystickCenterX + JOY_MOVE_THRESHOLD
  ) {
    joystickReady = false;
    return JOY_UP;
  }

  // Asagi
  if (
    xValue
    < joystickCenterX - JOY_MOVE_THRESHOLD
  ) {
    joystickReady = false;
    return JOY_DOWN;
  }

  return JOY_NONE;
}

// ==================================================
// JOYSTICK BUTONU
// ==================================================

bool readJoystickButton() {
  int reading = digitalRead(JOY_SW_PIN);

  if (reading != lastButtonReading) {
    lastButtonChangeTime = millis();
  }

  if (
    millis() - lastButtonChangeTime
    > BUTTON_DEBOUNCE_TIME
  ) {
    if (reading != stableButtonState) {
      stableButtonState = reading;

      if (stableButtonState != buttonIdleState) {
        lastButtonReading = reading;
        return true;
      }
    }
  }

  lastButtonReading = reading;
  return false;
}
