// ============================================================
//  SmartFeeder
//  Microcontroller : ESP32
//  Platform        : Arduino IDE
//  IoT Platform    : Blynk (Legacy)
//  Author          : Rivaldi
// ============================================================

// ----- Blynk Configuration (must be BEFORE includes) --------
#define BLYNK_PRINT Serial
#define BLYNK_TEMPLATE_ID  "TMPL6g1jjtina"
#define BLYNK_DEVICE_NAME  "SmartFeeder"
#define BLYNK_AUTH_TOKEN   "YOUR_BLYNK_AUTH_TOKEN"

// ----- Library Includes -------------------------------------
#include <WiFi.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <ESP32Servo.h>
#include <HX711.h>
#include <RTClib.h>
#include <BlynkSimpleEsp32.h>

// ----- WiFi Credentials -------------------------------------
char auth[] = BLYNK_AUTH_TOKEN;
char ssid[] = "YOUR_WIFI_SSID";
char pass[] = "YOUR_WIFI_PASSWORD";

// ----- Pin Definitions: Servo Motors ------------------------
#define MAGGOT_SERVO_PIN  14
#define PUR_SERVO_PIN     12
#define MIX_SERVO_PIN     13

// ----- Pin Definitions: Potentiometer & Buttons -------------
#define POT_PIN           32
#define BUTTON1_PIN       23
#define BUTTON2_PIN       19
#define BUTTON3_PIN       18
#define BUTTON4_PIN        5
#define CONFIRM_BUTTON_PIN 27
#define SET_BUTTON_PIN    15

// ----- Pin Definitions: HX711 Load Cell --------------------
#define HX711_DT  17
#define HX711_SCK 16

// ----- Blynk Virtual Pins -----------------------------------
#define VPIN_CHICKEN_SLIDER  V1
#define VPIN_CATEGORY_SLIDER V2
#define VPIN_WEIGHT_MONITOR  V3
#define VPIN_CONFIRM_BUTTON  V4

// ----- Object Instances -------------------------------------
LiquidCrystal_I2C lcd(0x27, 16, 2);

Servo servoMaggot;
Servo servoPur;
Servo servoMix;

HX711 scale;
RTC_DS3231 rtc;
DateTime feedTime;

// ----- Feed Weight Table ------------------------------------
// Each row: { maggot (g/ekor), pur (g/ekor), total (g/ekor) }
// Row index = Category - 1
int feedWeightTable[4][3] = {
  { 2, 18, 20},  // Category 1
  { 8, 32, 40},  // Category 2
  {12, 48, 60},  // Category 3
  {27, 63, 90}   // Category 4
};

// ----- State Variables --------------------------------------
int  numChickens  = 0;
int  feedCategory = 0;
int  maggotWeight = 0;
int  purWeight    = 0;
int  totalFeedWeight = 0;

bool isChickenCountSet      = false;
bool isCategorySelected     = false;
bool isChickenCountConfirmed = false;
bool isCategoryConfirmed    = false;
bool useSlider              = false;
bool blynkConfirmPressed    = false;
bool lastSetButtonState     = HIGH;  // Tracks previous SET_BUTTON state
bool isSetButtonOn          = false; // Current ON/OFF state of SET_BUTTON
bool isSettingComplete      = false; // True when configuration is done

// ----- Forward Declarations ---------------------------------
void handleCategoryInput(int category);
void giveFeed();
void resetSystem();
void setFeedWeights(int categoryIndex);
void dispenseFeed(Servo &servo, int targetWeight, const char* feedType, int &currentWeight);
void settingMode();
void runningMode();

// ============================================================
//  SETUP
// ============================================================
void setup() {
  Serial.begin(115200);

  // --- Connect to Blynk / WiFi ---
  Serial.println("Menghubungkan ke Blynk...");
  Blynk.begin(auth, ssid, pass);
  Serial.println("Terhubung ke WiFi");
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());

  // --- LCD ---
  lcd.begin();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Chicken Feeder");
  delay(2000);
  lcd.clear();

  // --- Servo Motors ---
  servoMaggot.attach(MAGGOT_SERVO_PIN);
  servoPur.attach(PUR_SERVO_PIN);
  servoMix.attach(MIX_SERVO_PIN);

  servoMaggot.write(0);
  servoPur.write(0);
  servoMix.write(0);

  // --- Load Cell (HX711) ---
  scale.begin(HX711_DT, HX711_SCK);
  scale.set_scale(851.70); // Calibration factor
  scale.tare();             // Zero the scale

  // --- Input Pins ---
  pinMode(POT_PIN,            INPUT);
  pinMode(BUTTON1_PIN,        INPUT_PULLUP);
  pinMode(BUTTON2_PIN,        INPUT_PULLUP);
  pinMode(BUTTON3_PIN,        INPUT_PULLUP);
  pinMode(BUTTON4_PIN,        INPUT_PULLUP);
  pinMode(CONFIRM_BUTTON_PIN, INPUT_PULLUP);
  pinMode(SET_BUTTON_PIN,     INPUT_PULLUP);

  // --- RTC DS3231 ---
  if (!rtc.begin()) {
    Serial.println("RTC tidak ditemukan!");
    while (1);
  }
  if (rtc.lostPower()) {
    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
  }
  // Uncomment the line below only when you need to re-sync the RTC:
  // rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));

  // --- Initial LCD Message ---
  lcd.setCursor(0, 0);
  lcd.print("Masukkan Jumlah");
  lcd.setCursor(0, 1);
  lcd.print("Ayam");

  Serial.println("SETUP DONE !!!");
}

// ============================================================
//  MAIN LOOP
// ============================================================
void loop() {
  Blynk.run();

  // --- Detect SET_BUTTON toggle with debounce ---
  bool currentSetButtonState = digitalRead(SET_BUTTON_PIN);

  if (currentSetButtonState != lastSetButtonState) {
    delay(50); // Simple debounce
    currentSetButtonState = digitalRead(SET_BUTTON_PIN);

    if (currentSetButtonState != lastSetButtonState) {
      lastSetButtonState = currentSetButtonState;

      if (currentSetButtonState == LOW) {
        isSetButtonOn = true;
        resetSystem();
        Serial.println("Setting Mode");
      } else {
        isSetButtonOn = false;
        Serial.println("Running Mode");
      }
    }
  }

  // --- Mode Dispatch ---
  if (isSetButtonOn) {
    settingMode();
  } else {
    if (isSettingComplete) {
      runningMode();
    } else {
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Complete Setting");
      lcd.setCursor(0, 1);
      lcd.print("to Run");
      Serial.println("Complete setting to run.");
      delay(2000);
    }
  }
}

// ============================================================
//  SETTING MODE
//  Guides the user through: chicken count → feed category
// ============================================================
void settingMode() {
  static bool displayInitMessage = false;

  // Show prompt only once when entering setting mode
  if (!displayInitMessage) {
    lcd.setCursor(0, 0);
    lcd.print("Masukkan Jumlah");
    lcd.setCursor(0, 1);
    lcd.print("Ayam");
    displayInitMessage = true;
  }

  // --- Step 1: Set number of chickens ---
  if (!isChickenCountSet) {
    if (!useSlider) {
      // Read potentiometer (inverted) and map to 1–10
      int potValue   = analogRead(POT_PIN);
      int potInverted = 4095 - potValue;
      numChickens    = map(potInverted, 0, 4095, 1, 10);

      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Jumlah Ayam: ");
      lcd.print(numChickens);
      delay(500);
    }

    // Wait for hardware or Blynk confirmation
    if (digitalRead(CONFIRM_BUTTON_PIN) == LOW || blynkConfirmPressed) {
      delay(500); // Debounce delay
      isChickenCountSet    = true;
      blynkConfirmPressed  = false;

      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Input kategori:");
    }
  }

  // --- Step 2: Select feed category via push buttons ---
  if (isChickenCountSet && !isCategorySelected) {
    if      (digitalRead(BUTTON1_PIN) == LOW) handleCategoryInput(1);
    else if (digitalRead(BUTTON2_PIN) == LOW) handleCategoryInput(2);
    else if (digitalRead(BUTTON3_PIN) == LOW) handleCategoryInput(3);
    else if (digitalRead(BUTTON4_PIN) == LOW) handleCategoryInput(4);
  }

  // --- Step 3: Mark setting complete ---
  if (isChickenCountSet && isCategorySelected) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Ready to Run");
    delay(1000);
    isSettingComplete = true;
  }
}

// ============================================================
//  RUNNING MODE
//  Dispenses feed every 5 minutes and shows the clock on LCD
// ============================================================
void runningMode() {
  DateTime now = rtc.now();

  // Trigger feeding every 300 seconds (5 minutes)
  if ((now - feedTime).totalseconds() >= 300) {
    giveFeed();
    feedTime = now;
  }

  // --- Serial Monitor: current time ---
  Serial.print("Waktu: ");
  Serial.print(now.hour(),   DEC); Serial.print(':');
  Serial.print(now.minute(), DEC); Serial.print(':');
  Serial.print(now.second(), DEC); Serial.println();

  // --- LCD: display HH:MM:SS ---
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Waktu: ");
  if (now.hour()   < 10) lcd.print('0');
  lcd.print(now.hour(),   DEC); lcd.print(':');
  if (now.minute() < 10) lcd.print('0');
  lcd.print(now.minute(), DEC); lcd.print(':');
  if (now.second() < 10) lcd.print('0');
  lcd.print(now.second(), DEC);

  delay(1000);
}

// ============================================================
//  HANDLE CATEGORY INPUT
//  Called when user presses a category button (1–4) or via Blynk
// ============================================================
void handleCategoryInput(int category) {
  feedCategory      = category;
  isCategorySelected = true;

  setFeedWeights(feedCategory);

  Serial.print("Kategori pakan dipilih: ");
  Serial.println(feedCategory);

  // Show selected category
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Kategori ");
  lcd.print(feedCategory);
  lcd.setCursor(0, 1);
  lcd.print(" terpilih");
  delay(3000);

  // Show calculated weights
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Maggot: ");
  lcd.print(maggotWeight);
  lcd.print(" g");
  lcd.setCursor(0, 1);
  lcd.print("Pur: ");
  lcd.print(purWeight);
  lcd.print(" g");
  delay(3000);

  lcd.clear();
}

// ============================================================
//  SET FEED WEIGHTS
//  Calculates total maggot/pur weight for the given category
//  and current chicken count
// ============================================================
void setFeedWeights(int categoryIndex) {
  maggotWeight     = feedWeightTable[categoryIndex - 1][0] * numChickens;
  purWeight        = feedWeightTable[categoryIndex - 1][1] * numChickens;
  totalFeedWeight  = feedWeightTable[categoryIndex - 1][2] * numChickens;
}

// ============================================================
//  DISPENSE FEED
//  Opens a servo until the load cell reads the target weight
// ============================================================
void dispenseFeed(Servo &servo, int targetWeight, const char* feedType, int &currentWeight) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(feedType);
  lcd.setCursor(0, 1);
  lcd.print("Target: ");
  lcd.print(targetWeight);
  lcd.print(" g");

  servo.write(40); // Open servo gate

  while (currentWeight < targetWeight) {
    currentWeight = scale.get_units();

    Serial.print("Berat ");
    Serial.print(feedType);
    Serial.print(": ");
    Serial.print(currentWeight);
    Serial.println(" g");

    lcd.setCursor(0, 1);
    lcd.print("Berat: ");
    lcd.print(currentWeight);
    lcd.print(" g ");

    Blynk.virtualWrite(VPIN_WEIGHT_MONITOR, currentWeight);
    delay(500);
  }

  servo.write(0); // Close servo gate
}

// ============================================================
//  RESET SYSTEM
//  Clears all state flags and zeroes the scale & servos
// ============================================================
void resetSystem() {
  isCategorySelected      = false;
  isCategoryConfirmed     = false;
  isChickenCountSet       = false;
  isChickenCountConfirmed = false;
  useSlider               = false;
  blynkConfirmPressed     = false;
  isSettingComplete       = false;

  lcd.clear();
  scale.tare();
  servoMaggot.write(0);
  servoPur.write(0);
  servoMix.write(0);
}

// ============================================================
//  GIVE FEED
//  Full feeding cycle: maggot → pur → mix → discharge
// ============================================================
void giveFeed() {
  int currentMaggotWeight = 0;
  int currentPurWeight    = 0;

  scale.tare(); // Zero scale before dispensing

  // --- Dispense maggot ---
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Maggot");
  if (currentMaggotWeight < maggotWeight) {
    dispenseFeed(servoMaggot, maggotWeight, "Maggot", currentMaggotWeight);
  }

  // --- Reset scale, then dispense pur ---
  scale.tare();
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Pur");
  if (currentPurWeight < purWeight) {
    dispenseFeed(servoPur, purWeight, "Pur", currentPurWeight);
  }

  // --- Mix and discharge ---
  servoMix.write(90); // Open mixer gate

  while (scale.get_units() > 0) {
    int currentWeight = scale.get_units();

    Serial.print("Berat tersisa: ");
    Serial.print(currentWeight);
    Serial.println(" g");

    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Mencampur...");
    lcd.setCursor(0, 1);
    lcd.print("Sisa: ");
    lcd.print(currentWeight);
    lcd.print(" g ");

    Blynk.virtualWrite(VPIN_WEIGHT_MONITOR, currentWeight);
    delay(1000);
  }

  delay(2000);
  servoMix.write(0); // Close mixer gate

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Feeding Done!");
  delay(3000);
}

// ============================================================
//  BLYNK CALLBACKS
// ============================================================

// V1 – Slider: set number of chickens
BLYNK_WRITE(VPIN_CHICKEN_SLIDER) {
  numChickens = param.asInt();
  useSlider   = true;

  Serial.print("Jumlah ayam diatur via Blynk: ");
  Serial.println(numChickens);

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Jumlah Ayam: ");
  lcd.print(numChickens);
}

// V4 – Button: confirm chicken count
BLYNK_WRITE(VPIN_CONFIRM_BUTTON) {
  blynkConfirmPressed = true;
  isChickenCountSet   = true;

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Input kategori:");
}

// V2 – Slider/Button: select feed category (1–4)
BLYNK_WRITE(VPIN_CATEGORY_SLIDER) {
  int category = param.asInt();
  handleCategoryInput(category);
}