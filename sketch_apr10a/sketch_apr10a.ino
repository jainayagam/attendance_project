#include <SPI.h>
#include <MFRC522.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Keypad.h>
#include <EEPROM.h>

#define SS_PIN 10
#define RST_PIN 9
#define SOLENOID_RELAY 8
#define LED_RELAY A3
#define PIR_PIN A2

MFRC522 rfid(SS_PIN, RST_PIN);
LiquidCrystal_I2C lcd(0x27, 16, 2);

const byte ROWS = 4;
const byte COLS = 4;
char keys[ROWS][COLS] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'}
};
byte rowPins[ROWS] = {2, 3, 4, 5};
byte colPins[COLS] = {6, 7, A0, A1};
Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

// EEPROM password
#define EEPROM_ADDR 0
#define DEFAULT_PASSWORD "279106"
String correctPassword = "";
String enteredPassword = "";
bool passwordMode = false;
bool changePasswordMode = false;
String newPasswordTemp = "";

// Wrong attempt counters
int rfidFailCount = 0;
int passFailCount = 0;
#define MAX_ATTEMPTS 3

// Lockout
bool systemLocked = false;
unsigned long lockoutStart = 0;
#define LOCKOUT_TIME 30000 // 30 seconds

// PIR variables
bool motionActive = false;
unsigned long motionTime = 0;
#define MOTION_DISPLAY_TIME 2000

// Entry counters
int countJaiJagan = 0;
int countVignesh = 0;
int countAshwin = 0;
int countPassword = 0;

// EEPROM Functions
void savePassword(String pwd) {
  for (int i = 0; i < 10; i++) {
    if (i < pwd.length()) EEPROM.write(EEPROM_ADDR + i, pwd[i]);
    else EEPROM.write(EEPROM_ADDR + i, 0);
  }
  Serial.println("Password saved to EEPROM!");
}

String loadPassword() {
  String pwd = "";
  for (int i = 0; i < 10; i++) {
    char c = EEPROM.read(EEPROM_ADDR + i);
    if (c == 0) break;
    pwd += c;
  }
  if (pwd.length() == 0) {
    pwd = DEFAULT_PASSWORD;
    savePassword(pwd);
  }
  return pwd;
}

// Show Ready
void showReady() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("System Ready!");
  lcd.setCursor(0, 1);
  lcd.print("Scan / Password");
  Serial.println("--- System Ready ---");
}

// Lockout
void activateLockout(String reason) {
  systemLocked = true;
  lockoutStart = millis();
  Serial.println("SYSTEM LOCKED 30s: " + reason);
  Serial.println("LOG:ALARM:" + reason + ":Security");

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("!! ALARM !!");
  lcd.setCursor(0, 1);
  lcd.print(reason);

  digitalWrite(LED_RELAY, LOW);
  delay(5000);
  digitalWrite(LED_RELAY, HIGH);

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("LOCKED 30 secs");
  lcd.setCursor(0, 1);
  lcd.print("Please wait...");
}

// Print Entry Counts
void printEntryCounts(String name) {
  Serial.println("Entry Counts:");
  Serial.println("   Jai Jagan  : " + String(countJaiJagan));
  Serial.println("   Vignesh E  : " + String(countVignesh));
  Serial.println("   Ashwin Raaj: " + String(countAshwin));
  Serial.println("   Password   : " + String(countPassword));
}

// Unlock Door
void unlockDoor(String name, String method) {
  rfidFailCount = 0;
  passFailCount = 0;

  if (name == "Jai Jagan") countJaiJagan++;
  else if (name == "Vignesh E") countVignesh++;
  else if (name == "Ashwin Raaj KE") countAshwin++;
  else if (name == "Access Granted") countPassword++;

  Serial.println("Access Granted: " + name);
  Serial.println("LOG:GRANTED:" + name + ":" + method + ":" + String(
    name == "Jai Jagan" ? countJaiJagan :
    name == "Vignesh E" ? countVignesh :
    name == "Ashwin Raaj KE" ? countAshwin : countPassword
  ));

  printEntryCounts(name);

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Welcome!");
  lcd.setCursor(0, 1);
  lcd.print(name);

  digitalWrite(SOLENOID_RELAY, LOW);
  delay(3000);
  digitalWrite(SOLENOID_RELAY, HIGH);

  delay(1000);

  enteredPassword = "";
  passwordMode = false;

  SPI.begin();
  rfid.PCD_Init();
  lcd.init();
  lcd.backlight();

  showReady();
}

// Access Denied
void accessDenied(String reason) {
  Serial.println("Access Denied: " + reason);
  Serial.println("LOG:DENIED:" + reason + ":Access");

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Access Denied!");
  lcd.setCursor(0, 1);
  lcd.print(reason);

  delay(2000);

  enteredPassword = "";
  passwordMode = false;

  showReady();
}

void setup() {
  Serial.begin(9600);
  SPI.begin();
  rfid.PCD_Init();
  lcd.init();
  lcd.backlight();

  pinMode(SOLENOID_RELAY, OUTPUT);
  pinMode(LED_RELAY, OUTPUT);
  pinMode(PIR_PIN, INPUT);

  digitalWrite(SOLENOID_RELAY, HIGH);
  digitalWrite(LED_RELAY, HIGH);

  correctPassword = loadPassword();
  Serial.println("Password loaded: " + correctPassword);

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Calibrating...");
  lcd.setCursor(0, 1);
  lcd.print("Please wait 30s");

  Serial.println("PIR Calibrating... wait 30 seconds!");
  delay(30000);

  Serial.println("Calibration Done!");
  showReady();
}

void loop() {

  // LOCKOUT CHECK
  if (systemLocked) {
    if (millis() - lockoutStart >= LOCKOUT_TIME) {
      systemLocked = false;
      rfidFailCount = 0;
      passFailCount = 0;
      Serial.println("System Unlocked!");
      showReady();
    } else {
      int motion = digitalRead(PIR_PIN);

      if (motion == HIGH && !motionActive) {
        motionActive = true;
        motionTime = millis();
        digitalWrite(LED_RELAY, LOW);
        Serial.println("Motion Detected during lockout!");
      }

      if (motionActive && (millis() - motionTime > MOTION_DISPLAY_TIME)) {
        motionActive = false;
        digitalWrite(LED_RELAY, HIGH);

        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("LOCKED 30 secs");
        lcd.setCursor(0, 1);
        lcd.print("Please wait...");
      }
      return;
    }
  }

  // PIR CHECK
  int motion = digitalRead(PIR_PIN);

  if (motion == HIGH && !motionActive && !passwordMode && !changePasswordMode) {
    motionActive = true;
    motionTime = millis();
    digitalWrite(LED_RELAY, LOW);

    Serial.println("Motion Detected!");
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Motion Detected!");
    lcd.setCursor(0, 1);
    lcd.print("Alert!!");
  }

  if (motionActive && (millis() - motionTime > MOTION_DISPLAY_TIME)) {
    motionActive = false;
    digitalWrite(LED_RELAY, HIGH);
    if (!passwordMode && !changePasswordMode) showReady();
  }

  // KEYPAD CHECK
  char key = keypad.getKey();

  if (key) {
    Serial.println("Key Pressed: " + String(key));

    if (changePasswordMode) {
      if (key == '#') {
        if (newPasswordTemp.length() >= 4) {
          correctPassword = newPasswordTemp;
          savePassword(correctPassword);

          lcd.clear();
          lcd.setCursor(0, 0);
          lcd.print("Password Changed");
          lcd.setCursor(0, 1);
          lcd.print("Successfully!");

          Serial.println("Password changed and saved!");
          delay(2000);
        } else {
          lcd.clear();
          lcd.setCursor(0, 0);
          lcd.print("Too Short!");
          lcd.setCursor(0, 1);
          lcd.print("Min 4 digits");
          delay(2000);
        }

        newPasswordTemp = "";
        changePasswordMode = false;
        passwordMode = false;
        showReady();
      }

      else if (key == '*') {
        newPasswordTemp = "";
        changePasswordMode = false;
        passwordMode = false;
        Serial.println("Password change cancelled");
        showReady();
      }

      else {
        newPasswordTemp += key;
        lcd.print("*");
      }
      return;
    }

    if (key == 'D') {
      enteredPassword = "";
      passwordMode = true;
      changePasswordMode = false;

      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Old Password:");
      lcd.setCursor(0, 1);

      Serial.println("Enter old password");
    }

    else if (key == '*') {
      enteredPassword = "";
      passwordMode = true;
      motionActive = false;

      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Enter Password:");
      lcd.setCursor(0, 1);

      Serial.println("Password mode started...");
    }

    else if (key == '#') {
      if (passwordMode && !changePasswordMode) {
        Serial.println("Password Entered: " + enteredPassword);

        if (enteredPassword == correctPassword) {
          passFailCount = 0;
          unlockDoor("Access Granted", "Keypad");
        } else {
          passFailCount++;
          Serial.println("Wrong password! Attempt: " + String(passFailCount));

          if (passFailCount >= MAX_ATTEMPTS) {
            passFailCount = 0;
            activateLockout("3x Wrong Pass!");
          } else {
            lcd.clear();
            lcd.setCursor(0, 0);
            lcd.print("Wrong Password!");
            lcd.setCursor(0, 1);
            lcd.print("Attempt " + String(passFailCount) + "/3");

            delay(2000);
            enteredPassword = "";
            passwordMode = false;
            showReady();
          }
        }
      }
    }

    else {
      if (passwordMode) {
        enteredPassword += key;
        lcd.print("*");
      }
    }
  }

  // RFID CHECK
  if (rfid.PICC_IsNewCardPresent() && rfid.PICC_ReadCardSerial()) {

    byte b0 = rfid.uid.uidByte[0];
    byte b1 = rfid.uid.uidByte[1];
    byte b2 = rfid.uid.uidByte[2];
    byte b3 = rfid.uid.uidByte[3];

    Serial.print("Card UID: ");
    Serial.print(b0, HEX); Serial.print(" ");
    Serial.print(b1, HEX); Serial.print(" ");
    Serial.print(b2, HEX); Serial.print(" ");
    Serial.println(b3, HEX);

    if (b0==0x76 && b1==0xDA && b2==0xCA && b3==0x06) {
      unlockDoor("Jai Jagan", "RFID");
    }
    else if (b0==0xE9 && b1==0xE6 && b2==0xFD && b3==0x06) {
      unlockDoor("Vignesh E", "RFID");
    }
    else if (b0==0x63 && b1==0xA7 && b2==0x88 && b3==0xFC) {
      unlockDoor("Ashwin Raaj KE", "RFID");
    }
    else {
      rfidFailCount++;

      Serial.println("Unknown card! Attempt: " + String(rfidFailCount));

      if (rfidFailCount >= MAX_ATTEMPTS) {
        rfidFailCount = 0;
        activateLockout("3x Wrong Card!");
      } else {
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Access Denied!");
        lcd.setCursor(0, 1);
        lcd.print("Attempt " + String(rfidFailCount) + "/3");

        delay(2000);
        showReady();
      }
    }

    rfid.PICC_HaltA();
    rfid.PCD_StopCrypto1();
    rfid.PCD_Init();
  }
}