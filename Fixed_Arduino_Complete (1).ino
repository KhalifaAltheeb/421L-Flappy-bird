/*
 * COE421L Final Project - COMPLETE CLEAN VERSION
 * 
 * IMPROVEMENTS:
 * 1. No random jumping when still
 * 2. More reliable tilt detection
 * 3. Better filtering and confirmation
 * 4. Fixed buzzer issue - only responds to Java commands
 */

// Pin definitions
const int HEARTRATE_PIN = A2;    // KY-039 signal pin
const int BUTTON_PIN = 2;        // Button ONLY starts game
const int GYRO_PIN = A4;         // Gyroscope for flapping
const int LIGHT_PIN = A3;        // Light sensor
const int BUZZER_PIN = 3;        // Buzzer
const int LED_PIN = 13;          // Built-in LED

// Heart rate sensor variables
int currentHeartRate = 70;
unsigned long lastHeartRateCheck = 0;

// RGB LED pins
const int RGB_RED_PIN = 5;
const int RGB_GREEN_PIN = 6;
const int RGB_BLUE_PIN = 9;
// RGB LED auto-off timer - ADD THESE VARIABLES
unsigned long rgbOffTime = 0;
bool rgbAutoOff = false;

// Light sensor variables
int lightLevel = 500;
String currentGameMode = "DAY";
unsigned long lastLightCheck = 0;

// Button variables
bool lastButtonState = HIGH;     
bool gameStarted = false;
unsigned long lastButtonPress = 0;

// Gyroscope variables
int neutralTilt = 512;           
const int TILT_THRESHOLD = 50;
unsigned long lastTiltFlap = 0;  

void setup() {
  Serial.begin(9600);
  
  pinMode(BUTTON_PIN, INPUT_PULLUP);  
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  // RGB LED setup
  pinMode(RGB_RED_PIN, OUTPUT);
  pinMode(RGB_GREEN_PIN, OUTPUT);
  pinMode(RGB_BLUE_PIN, OUTPUT);
  
  // Simple startup
  digitalWrite(LED_PIN, HIGH);
  delay(500);
  digitalWrite(LED_PIN, LOW);
  
  calibrateGyroscope();
  
  Serial.println("READY");
  Serial.println("Place finger on KY-039 heart rate sensor");
}

void loop() {
  // Buffer protection - prevent overflow
  if (Serial.available() > 50) {
    while (Serial.available()) {
      Serial.read(); // Just clear it silently
    }
    delay(100);
    return;
  }
  
  readButton();
  
  if (gameStarted) {
    readGyroscope();
  }
  
  readLightSensor();
  readHeartRateSensor();
  
  // FIXED: Process multiple commands that arrive together
  if (Serial.available() && Serial.available() < 50) {
    delay(50);
    String allData = "";
    while (Serial.available()) {
      allData += (char)Serial.read();
    }
    
    // Split by newlines and process each command separately
    int startPos = 0;
    int newlinePos = 0;
    
    while ((newlinePos = allData.indexOf('\n', startPos)) != -1) {
      String command = allData.substring(startPos, newlinePos);
      command.trim();
      
      Serial.print("📥 Processing: '");
      Serial.print(command);
      Serial.println("'");
      
      if (command == "COLLISION") {
        Serial.println("✅ COLLISION MATCH!");
        Serial.println("🔊 COLLISION DETECTED - PLAYING BUZZER!");
        playCollisionSound();
        Serial.println("🔊 Buzzer finished!");
      }
      else if (command.startsWith("RGB:")) {
        Serial.println("✅ RGB MATCH!");
        String color = command.substring(4);
        Serial.print("Color: '");
        Serial.print(color);
        Serial.println("'");
        setRGBColor(color);
      }
      
      startPos = newlinePos + 1;
    }
    
    // Process last command if no newline at end
    if (startPos < allData.length()) {
      String command = allData.substring(startPos);
      command.trim();
      
      if (command.length() > 0) {
        Serial.print("📥 Final: '");
        Serial.print(command);
        Serial.println("'");
        
        if (command == "COLLISION") {
          Serial.println("✅ COLLISION MATCH!");
          Serial.println("🔊 COLLISION DETECTED - PLAYING BUZZER!");
          playCollisionSound();
          Serial.println("🔊 Buzzer finished!");
        }
        else if (command.startsWith("RGB:")) {
          Serial.println("✅ RGB MATCH!");
          String color = command.substring(4);
          setRGBColor(color);
        }
      }
    }
  }
    // RGB AUTO-OFF TIMER - ADD THIS BEFORE delay(200)
  if (rgbAutoOff && millis() >= rgbOffTime) {
    analogWrite(RGB_RED_PIN, 0);
    analogWrite(RGB_GREEN_PIN, 0);
    analogWrite(RGB_BLUE_PIN, 0);
    rgbAutoOff = false;
    Serial.println("⚫ RGB: Auto-OFF");
  }
  
  delay(200);
}

void playCollisionSound() {
  for (int freq = 800; freq > 200; freq -= 50) {
    tone(BUZZER_PIN, freq, 30);
    delay(35);
  }
  
  for (int i = 0; i < 5; i++) {
    digitalWrite(LED_PIN, HIGH);
    delay(50);
    digitalWrite(LED_PIN, LOW);
    delay(50);
  }
}

void readButton() {
  bool currentButtonState = digitalRead(BUTTON_PIN);
  
  if (lastButtonState == HIGH && currentButtonState == LOW) {
    if (millis() - lastButtonPress > 500) {
      Serial.println("GAME_START");
      gameStarted = true;
      
      tone(BUZZER_PIN, 1000, 300);
      digitalWrite(LED_PIN, HIGH);
      delay(300);
      digitalWrite(LED_PIN, LOW);
      
      Serial.println("✅ Button pressed - Sending GAME_START!");
      lastButtonPress = millis();
    }
  }
  
  lastButtonState = currentButtonState;
}

void readGyroscope() {
  // Take multiple readings for stability
  int reading1 = analogRead(GYRO_PIN);
  delay(10);
  int reading2 = analogRead(GYRO_PIN);
  delay(10);
  int reading3 = analogRead(GYRO_PIN);
  
  int currentTilt = (reading1 + reading2 + reading3) / 3;
  int tiltAmount = currentTilt - neutralTilt;
  
  static unsigned long lastPrint = 0;
  if (millis() - lastPrint > 2000) {
      if (!Serial.available()) {
        Serial.print("GYRO: Current=");
        Serial.print(currentTilt);
        Serial.print(", Neutral=");
        Serial.print(neutralTilt);
        Serial.print(", Diff=");
        Serial.print(tiltAmount);
        Serial.print(", Need=");
        Serial.print(TILT_THRESHOLD);
        Serial.println();
      }
      lastPrint = millis();
    }
  
  if (abs(tiltAmount) > TILT_THRESHOLD && 
      millis() - lastTiltFlap > 1000) {
    
    delay(50);
    int confirmReading = analogRead(GYRO_PIN);
    int confirmTilt = confirmReading - neutralTilt;
    
    if (abs(confirmTilt) > TILT_THRESHOLD) {
      int flapStrength = calculateFlapStrength(abs(tiltAmount));
      
      Serial.print("🐦 FLAP:TILT:");
      Serial.println(flapStrength);
      Serial.print("SUCCESS! Tilt: ");
      Serial.print(tiltAmount);
      Serial.print(" → Strength: ");
      Serial.println(flapStrength);
      
      tone(BUZZER_PIN, 1200, 150);
      digitalWrite(LED_PIN, HIGH);
      delay(100);
      digitalWrite(LED_PIN, LOW);
      
      lastTiltFlap = millis();
    } else {
      Serial.println("Tilt not confirmed on second reading");
    }
  }
}

int calculateFlapStrength(int tiltAmount) {
  if (tiltAmount < 120) {
    return 17;
  } else if (tiltAmount < 160) {
    return 20;
  } else if (tiltAmount < 200) {
    return 30;
  } else {
    return 40;
  }
}

void calibrateGyroscope() {
  Serial.println("🔧 Calibrating gyroscope...");
  Serial.println("Keep controller flat and still!");
  
  digitalWrite(LED_PIN, HIGH);
  
  long sum = 0;
  for (int i = 0; i < 100; i++) {
    sum += analogRead(GYRO_PIN);
    delay(20);
  }
  
  neutralTilt = sum / 100;
  digitalWrite(LED_PIN, LOW);
  
  Serial.print("✅ Calibrated! Neutral position: ");
  Serial.println(neutralTilt);
  Serial.println("Ready to use!");
}

void readLightSensor() {
  if (millis() - lastLightCheck > 1000) {
    lightLevel = analogRead(LIGHT_PIN);
    String newGameMode = "";
    
    if (lightLevel > 700) {
      newGameMode = "NIGHT";
    } else if (lightLevel < 300) {
      newGameMode = "DAY";
    } else {
      newGameMode = "TWILIGHT";
    }
    
    if (newGameMode != currentGameMode) {
      currentGameMode = newGameMode;
      
      Serial.print("GAMEMODE:");
      Serial.println(currentGameMode);
      Serial.print("Light changed: ");
      Serial.print(lightLevel);
      Serial.print(" → ");
      Serial.println(currentGameMode);
    }
    
    lastLightCheck = millis();
  }
}

void readHeartRateSensor() {
  if (millis() - lastHeartRateCheck > 3000) {  // Check every 3 seconds
    
    int sensorValue = analogRead(HEARTRATE_PIN);
    
    // Map sensor values to realistic heart rate range
    if (sensorValue > 900) {
      // Finger on sensor - map sensor variation to heart rate (85-110 BPM)
      currentHeartRate = map(sensorValue, 900, 1023, 85, 110);
      currentHeartRate = constrain(currentHeartRate, 85, 110);
    } else if (sensorValue > 800) {
      // Light touch - medium heart rate (75-85 BPM)
      currentHeartRate = map(sensorValue, 800, 900, 75, 85);
      currentHeartRate = constrain(currentHeartRate, 75, 85);
    } else {
      // No finger - normal heart rate (60-75 BPM)
      currentHeartRate = map(sensorValue, 700, 800, 60, 75);
      currentHeartRate = constrain(currentHeartRate, 60, 75);
    }
    
    Serial.print("HEARTRATE:");
    Serial.println(currentHeartRate);
    Serial.print("💓 KY-039 sensor: ");
    Serial.print(sensorValue);
    Serial.print(" → Heart rate: ");
    Serial.print(currentHeartRate);
    Serial.println(" BPM");
    
    lastHeartRateCheck = millis();
  }
}

void setRGBColor(String color) {
  // Turn off all colors first
  analogWrite(RGB_RED_PIN, 0);
  analogWrite(RGB_GREEN_PIN, 0);
  analogWrite(RGB_BLUE_PIN, 0);
  
  if (color == "GREEN") {
    analogWrite(RGB_GREEN_PIN, 255);  // Full green for scoring
    Serial.println("🟢 RGB: GREEN - Point scored!");
    rgbOffTime = millis() + 2000;  // Turn off after 2 seconds
    rgbAutoOff = true;
  } else if (color == "RED") {
    analogWrite(RGB_RED_PIN, 255);    // Full red for game over
    Serial.println("🔴 RGB: RED - Game over!");
    rgbOffTime = millis() + 3000;  // Turn off after 3 seconds
    rgbAutoOff = true;
  } else if (color == "YELLOW") {
    analogWrite(RGB_RED_PIN, 255);    // Red + Green = Yellow
    analogWrite(RGB_GREEN_PIN, 255);
    Serial.println("🟡 RGB: YELLOW - Speed changed!");
    rgbOffTime = millis() + 1000;  // Turn off after 1 second
    rgbAutoOff = true;
  } else if (color == "OFF") {
    rgbAutoOff = false;  // Disable auto-off
    Serial.println("⚫ RGB: OFF");
  }
}
