#include <Arduino_GFX_Library.h>
#include <XPT2046_Touchscreen.h>
#include <Preferences.h>
#include <Fonts/FreeMonoBold18pt7b.h>
#include <math.h>

// Touch screen pins for CYD
#define XPT2046_IRQ 36   
#define XPT2046_MOSI 32  
#define XPT2046_MISO 39
#define XPT2046_CLK 25   
#define XPT2046_CS 33    

// Display pins
#define BL_PIN 21
#define BOOT_PIN 0

// Remove color redefinitions - use library defaults

// Hardware objects
Arduino_DataBus *bus = new Arduino_HWSPI(2 /* DC */, 15 /* CS */, 14 /* SCK */, 13 /* MOSI */, 12 /* MISO */);
Arduino_GFX *gfx = new Arduino_ILI9341(bus, 22 /* RST */, 0 /* rotation */, false /* IPS */);
SPIClass touchSPI = SPIClass(VSPI);
XPT2046_Touchscreen ts(XPT2046_CS, XPT2046_IRQ);
Preferences preferences;

// Time variables
int hours = 12;
int minutes = 34;
int seconds = 56;
bool is24Hour = true;
unsigned long lastSecond = 0;

// Mode variables
int currentMode = 0;
const int numModes = 17; // 18 minus the crashed parasite mode
bool demoMode = true;
unsigned long lastModeChange = 0;
const unsigned long demoInterval = 10000; // 10 seconds

// Touch variables
bool lastTouchState = false;
unsigned long touchTime = 0;

// Boot button variables
bool bootPressed = false;
unsigned long bootPressTime = 0;
bool inTimeSet = false;

// Animation variables
float animTime = 0;
float waveOffset = 0;
int matrixDrops[40];
unsigned long lastMatrixUpdate = 0;
float bounceY[3] = {0, 0, 0}; // Hours, minutes, seconds bounce positions
float bounceVel[3] = {0, 0, 0};
float orbitAngle[6] = {0, 0, 0, 0, 0, 0}; // H1, H2, M1, M2, S1, S2
float magneticOffset[6] = {0, 0, 0, 0, 0, 0};
bool brokenSegments[6][7]; // 6 digits, 7 segments each
float drunkOffset[6][2]; // x, y offsets for drunk mode
float fireworkTimer = 0;

// Effects variables
struct Particle {
  float x, y, vx, vy;
  int color;
  bool active;
  float life;
};
Particle particles[100];
int particleCount = 0;

// Matrix characters
const char matrixChars[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz!@#$%^&*()";

// Mode names
const char* modeNames[] = {
  "CLASSIC", "MATRIX", "WAVE", "MELTING", "DIGITAL", "ANALOG", 
  "BOUNCING", "FIREWORKS", "SHADOW", "NEON", "GHOST", "ORBIT",
  "MAGNETIC", "RAIN", "BROKEN", "WAVES", "DRUNK"
};

void initParticles() {
  for(int i = 0; i < 100; i++) {
    particles[i].active = false;
  }
}

void addParticle(float x, float y, float vx, float vy, int color) {
  for(int i = 0; i < 100; i++) {
    if(!particles[i].active) {
      particles[i].x = x;
      particles[i].y = y;
      particles[i].vx = vx;
      particles[i].vy = vy;
      particles[i].color = color;
      particles[i].active = true;
      particles[i].life = 1.0;
      break;
    }
  }
}

void updateParticles() {
  for(int i = 0; i < 100; i++) {
    if(particles[i].active) {
      particles[i].x += particles[i].vx;
      particles[i].y += particles[i].vy;
      particles[i].vy += 0.1; // gravity
      particles[i].life -= 0.02;
      
      if(particles[i].life <= 0 || particles[i].y > 240) {
        particles[i].active = false;
      }
    }
  }
}

void drawParticles() {
  for(int i = 0; i < 100; i++) {
    if(particles[i].active) {
      int alpha = (int)(particles[i].life * 255);
      gfx->drawPixel((int)particles[i].x, (int)particles[i].y, particles[i].color);
    }
  }
}

void initMatrixDrops() {
  for(int i = 0; i < 40; i++) {
    matrixDrops[i] = random(-100, 0);
  }
}

void drawMatrixRain() {
  // Fade screen slightly
  gfx->fillScreen(0x0020); // Very dark green
  
  for(int col = 0; col < 40; col++) {
    int x = col * 8;
    
    // Draw falling characters
    for(int i = 0; i < 10; i++) {
      int y = matrixDrops[col] + (i * 12);
      if(y >= 0 && y < 240) {
        int brightness = 255 - (i * 25);
        if(brightness < 0) brightness = 0;
        
        int color = ((brightness >> 3) << 5); // Green only
        
        char c = matrixChars[random(0, strlen(matrixChars))];
        gfx->setCursor(x, y);
        gfx->setTextColor(color);
        gfx->setTextSize(1);
        gfx->print(c);
      }
    }
    
    matrixDrops[col]++;
    if(matrixDrops[col] > 240) {
      matrixDrops[col] = random(-100, -10);
    }
  }
}

void drawAnalogClock() {
  int centerX = 160;
  int centerY = 120;
  int radius = 80;
  
  // Clear screen
  gfx->fillScreen(BLACK);
  
  // Draw clock face
  gfx->drawCircle(centerX, centerY, radius, WHITE);
  
  // Draw hour marks
  for(int i = 0; i < 12; i++) {
    float angle = (i * 30 - 90) * PI / 180;
    int x1 = centerX + cos(angle) * (radius - 10);
    int y1 = centerY + sin(angle) * (radius - 10);
    int x2 = centerX + cos(angle) * (radius - 5);
    int y2 = centerY + sin(angle) * (radius - 5);
    gfx->drawLine(x1, y1, x2, y2, WHITE);
  }
  
  // Calculate angles
  float hourAngle = ((hours % 12) * 30 + minutes * 0.5 - 90) * PI / 180;
  float minuteAngle = (minutes * 6 - 90) * PI / 180;
  float secondAngle = (seconds * 6 - 90) * PI / 180;
  
  // Draw hands
  // Hour hand
  int hx = centerX + cos(hourAngle) * 40;
  int hy = centerY + sin(hourAngle) * 40;
  gfx->drawLine(centerX, centerY, hx, hy, WHITE);
  
  // Minute hand
  int mx = centerX + cos(minuteAngle) * 60;
  int my = centerY + sin(minuteAngle) * 60;
  gfx->drawLine(centerX, centerY, mx, my, WHITE);
  
  // Second hand
  int sx = centerX + cos(secondAngle) * 70;
  int sy = centerY + sin(secondAngle) * 70;
  gfx->drawLine(centerX, centerY, sx, sy, RED);
  
  // Center dot
  gfx->fillCircle(centerX, centerY, 3, WHITE);
}

void drawTimeString(int x, int y, int color, bool shadow = false, bool neon = false) {
  char timeStr[15];
  if(is24Hour) {
    sprintf(timeStr, "%02d:%02d:%02d", hours, minutes, seconds);
  } else {
    int displayHour = hours;
    if(displayHour == 0) displayHour = 12;
    else if(displayHour > 12) displayHour -= 12;
    sprintf(timeStr, "%2d:%02d:%02d", displayHour, minutes, seconds);
  }
  
  gfx->setFont(&FreeMonoBold18pt7b);
  
  if(shadow) {
    gfx->setTextColor(BLACK);
    gfx->setCursor(x + 3, y + 3);
    gfx->print(timeStr);
  }
  
  if(neon) {
    // Outer glow - very dark blue
    gfx->setTextColor(0x0010); // Very dark blue glow
    for(int dx = -2; dx <= 2; dx++) {
      for(int dy = -2; dy <= 2; dy++) {
        if(dx != 0 || dy != 0) {
          gfx->setCursor(x + dx, y + dy);
          gfx->print(timeStr);
        }
      }
    }
    
    // Medium glow - medium blue
    gfx->setTextColor(0x0218); // Medium blue glow
    gfx->setCursor(x - 1, y - 1);
    gfx->print(timeStr);
    gfx->setCursor(x + 1, y + 1);
    gfx->print(timeStr);
  }
  
  gfx->setTextColor(color);
  gfx->setCursor(x, y);
  gfx->print(timeStr);
  
  // Draw AM/PM below the clock with matching glow effects
  if(!is24Hour) {
    const char* ampm = (hours < 12) ? "AM" : "PM";
    
    if(neon) {
      // Apply same neon glow to AM/PM
      gfx->setTextColor(0x0010); // Dark glow
      for(int dx = -2; dx <= 2; dx++) {
        for(int dy = -2; dy <= 2; dy++) {
          if(dx != 0 || dy != 0) {
            gfx->setCursor(x + 50 + dx, y + 35 + dy);
            gfx->print(ampm);
          }
        }
      }
      gfx->setTextColor(0x0218); // Medium glow
      gfx->setCursor(x + 50 - 1, y + 35 - 1);
      gfx->print(ampm);
      gfx->setCursor(x + 50 + 1, y + 35 + 1);
      gfx->print(ampm);
    }
    
    gfx->setTextColor(color);
    gfx->setCursor(x + 50, y + 35); // Below the clock
    gfx->print(ampm);
  }
}

void setup() {
  Serial.begin(115200);
  Serial.println("CYD Melting Clock Starting...");
  
  // Initialize preferences
  preferences.begin("meltingclock", false);
  currentMode = preferences.getInt("mode", 0);
  demoMode = preferences.getBool("demoMode", true); // Load demo mode setting
  is24Hour = preferences.getBool("is24Hour", true); // Load 12/24 hour format
  
  // Initialize backlight
  pinMode(BL_PIN, OUTPUT);
  digitalWrite(BL_PIN, HIGH);
  
  // Initialize display
  gfx->begin();
  gfx->setRotation(1); // Landscape
  gfx->fillScreen(BLACK);
  
  // Startup screen
  gfx->setFont(&FreeMonoBold18pt7b);
  gfx->setTextColor(CYAN);
  gfx->setCursor(40, 80);
  gfx->print("Melting Clock");
  gfx->setFont();
  gfx->setTextSize(1);
  gfx->setCursor(110, 140);
  gfx->print("18 Visual Modes");
  delay(2000);
  
  // Initialize touch
  touchSPI.begin(XPT2046_CLK, XPT2046_MISO, XPT2046_MOSI, XPT2046_CS);
  ts.begin(touchSPI);
  ts.setRotation(1);
  
  // Initialize boot button
  pinMode(BOOT_PIN, INPUT_PULLUP);
  
  // Initialize effects
  initParticles();
  initMatrixDrops();
  
  // Initialize broken segments randomly
  for(int i = 0; i < 6; i++) {
    for(int j = 0; j < 7; j++) {
      brokenSegments[i][j] = random(0, 100) < 80; // 80% chance visible
    }
  }
  
  // Initialize drunk offsets
  for(int i = 0; i < 6; i++) {
    drunkOffset[i][0] = 0;
    drunkOffset[i][1] = 0;
  }
  
  Serial.println("Initialization complete!");
}

void updateTime() {
  unsigned long now = millis();
  
  if(now - lastSecond >= 1000) {
    lastSecond = now;
    seconds++;
    
    if(seconds >= 60) {
      seconds = 0;
      minutes++;
      
      if(minutes >= 60) {
        minutes = 0;
        hours++;
        
        if(hours >= 24) {
          hours = 0;
        }
      }
    }
  }
}

void handleTouch() {
  if (ts.tirqTouched() && ts.touched()) {
    if (millis() - touchTime > 200) { // 200ms debounce
      touchTime = millis();
      
      TS_Point p = ts.getPoint();
      
      // Convert touch coordinates to screen coordinates 
      int x = map(p.x, 200, 3700, 0, 320);
      int y = map(p.y, 240, 3800, 0, 240);
      
      Serial.printf("Touch detected: raw(%d,%d) -> screen(%d,%d)\n", p.x, p.y, x, y);
      
      if (!inTimeSet) {
        // Normal mode - cycle through visual modes
        currentMode = (currentMode + 1) % numModes;
        preferences.putInt("mode", currentMode);
        
        Serial.print("Mode changed to: ");
        Serial.println(modeNames[currentMode]);
        
        // Reset mode-specific variables
        animTime = 0;
        waveOffset = 0;
        fireworkTimer = 0;
        initParticles();
        
        // Show mode name briefly
        gfx->fillRect(0, 200, 320, 40, BLACK);
        gfx->setFont();
        gfx->setTextColor(YELLOW);
        gfx->setTextSize(1);
        gfx->setCursor(10, 220);
        gfx->print("Mode ");
        gfx->print(currentMode + 1);
        gfx->print(": ");
        gfx->print(modeNames[currentMode]);
        delay(1000); // Show mode name for 1 second
      } else {
        // PRECISE DIGIT TOUCH CONTROL
        // Time displays as HH:MM:SS at position (80, 120) with FreeMonoBold18pt7b
        // Each digit has approximate boundaries based on font width
        
        Serial.printf("Time setting touch at (%d,%d)\n", x, y);
        
        // Check if touch is in the time display area (y between 90-140)
        if (y >= 90 && y <= 140) {
          // Digit positions (approximate with FreeMonoBold18pt7b):
          // H1: x 80-105, H2: x 105-130, colon: 130-140
          // M1: x 140-165, M2: x 165-190, colon: 190-200  
          // S1: x 200-225, S2: x 225-250
          
          if (x >= 80 && x < 105) {
            // First hour digit (tens)
            int h1 = hours / 10;
            h1 = (h1 + 1) % 3; // 0,1,2 for hours 00-29
            if (h1 == 3) h1 = 0;
            int h2 = hours % 10;
            hours = h1 * 10 + h2;
            if (hours > 23) hours = h1 * 10; // Keep within 24h
            Serial.printf("Hour tens digit changed to: %d (total hours: %d)\n", h1, hours);
            
          } else if (x >= 105 && x < 130) {
            // Second hour digit (ones)
            int h1 = hours / 10;  
            int h2 = hours % 10;
            h2 = (h2 + 1) % 10;
            hours = h1 * 10 + h2;
            if (hours > 23) hours = h1 * 10; // Keep within 24h
            Serial.printf("Hour ones digit changed to: %d (total hours: %d)\n", h2, hours);
            
          } else if (x >= 140 && x < 165) {
            // First minute digit (tens)
            int m1 = minutes / 10;
            m1 = (m1 + 1) % 6; // 0-5 for minutes 00-59
            int m2 = minutes % 10;
            minutes = m1 * 10 + m2;
            Serial.printf("Minute tens digit changed to: %d (total minutes: %d)\n", m1, minutes);
            
          } else if (x >= 165 && x < 190) {
            // Second minute digit (ones)
            int m1 = minutes / 10;
            int m2 = minutes % 10;
            m2 = (m2 + 1) % 10;
            minutes = m1 * 10 + m2;
            Serial.printf("Minute ones digit changed to: %d (total minutes: %d)\n", m2, minutes);
            
          } else if (x >= 200 && x < 225) {
            // First second digit (tens)
            int s1 = seconds / 10;
            s1 = (s1 + 1) % 6; // 0-5 for seconds 00-59
            int s2 = seconds % 10;
            seconds = s1 * 10 + s2;
            Serial.printf("Second tens digit changed to: %d (total seconds: %d)\n", s1, seconds);
            
          } else if (x >= 225 && x < 250) {
            // Second second digit (ones)
            int s1 = seconds / 10;
            int s2 = seconds % 10; 
            s2 = (s2 + 1) % 10;
            seconds = s1 * 10 + s2;
            Serial.printf("Second ones digit changed to: %d (total seconds: %d)\n", s2, seconds);
          }
        } else if (y >= 160 && y < 185) {
          // Demo mode toggle area
          demoMode = !demoMode;
          preferences.putBool("demoMode", demoMode);
          Serial.printf("Demo mode toggled: %s\n", demoMode ? "ON" : "OFF");
          
        } else if (y >= 185 && y < 210) {
          // 12/24 hour format toggle area
          is24Hour = !is24Hour;
          preferences.putBool("is24Hour", is24Hour);
          Serial.printf("Time format toggled: %s\n", is24Hour ? "24H" : "12H");
          
        } else if (y > 210) {
          // Bottom area - exit time setting
          inTimeSet = false;
          Serial.println("Exiting time setting mode");
        }
      }
    }
  }
}

void handleBootButton() {
  bool pressed = !digitalRead(BOOT_PIN);
  
  if (pressed && !bootPressed) {
    bootPressTime = millis();
    Serial.println("Boot button pressed");
  }
  
  if (!pressed && bootPressed) {
    unsigned long pressDuration = millis() - bootPressTime;
    Serial.printf("Boot button released after %lu ms\n", pressDuration);
    
    if (pressDuration > 1000) {  // Long press - time setting (BACK TO ORIGINAL)
      inTimeSet = !inTimeSet;
      if (inTimeSet) {
        Serial.println("*** ENTERING TIME SETTING MODE ***");
      } else {
        Serial.println("*** EXITING TIME SETTING MODE ***");
      }
    }
  }
  
  bootPressed = pressed;
}

void handleDemoMode() {
  if(demoMode && !inTimeSet) {
    if(millis() - lastModeChange > demoInterval) {
      lastModeChange = millis();
      currentMode = (currentMode + 1) % numModes;
      
      // Reset mode-specific variables
      animTime = 0;
      waveOffset = 0;
      fireworkTimer = 0;
      initParticles();
    }
  }
}

void drawMode() {
  animTime += 0.05;
  
  switch(currentMode) {
    case 0: { // CLASSIC - Improved with border and better bouncing
      gfx->fillScreen(BLACK);
      
      // Draw decorative border
      gfx->drawRect(10, 10, 300, 220, WHITE);
      gfx->drawRect(12, 12, 296, 216, WHITE);
      
      // Smooth bouncing motion - more natural
      float bounceY = sin(animTime * 1.2) * 20;
      float bounceX = cos(animTime * 0.8) * 15;
      
      // Center the time display properly (adjust X position based on 12/24 hour format)
      int centerX = is24Hour ? 80 : 60; // Move left for 12H format with AM/PM
      
      // Draw time with subtle movement, centered
      drawTimeString(centerX + bounceX, 120 + bounceY, WHITE);
      
      // Add title
      gfx->setFont();
      gfx->setTextSize(1);
      gfx->setTextColor(CYAN);
      gfx->setCursor(25, 25);
      gfx->print("CLASSIC");
      break;
    }
      
    case 1: { // MATRIX - Rain behind stable clock
      // Only clear the matrix area, not the clock area
      static unsigned long lastMatrixDraw = 0;
      static char lastTimeStr[10] = "";
      
      // Draw matrix rain effect in lower portion
      if (millis() - lastMatrixDraw > 100) { // Update every 100ms
        // Fade the matrix area only (below clock)
        for(int y = 60; y < 240; y++) {
          for(int x = 0; x < 320; x++) {
            // Simple fade by drawing dark pixels occasionally
            if(random(0, 20) == 0) {
              gfx->drawPixel(x, y, 0x0020); // Very dark green
            }
          }
        }
        
        // Draw falling matrix characters in lower area only
        for(int col = 0; col < 40; col++) {
          int x = col * 8;
          
          // Draw falling characters below the clock
          for(int i = 0; i < 8; i++) {
            int y = (matrixDrops[col] + (i * 12)) + 60; // Start below clock
            if(y >= 60 && y < 240) {
              int brightness = 255 - (i * 30);
              if(brightness < 0) brightness = 0;
              
              int color = ((brightness >> 3) << 5); // Green only
              
              char c = matrixChars[random(0, strlen(matrixChars))];
              gfx->setCursor(x, y);
              gfx->setTextColor(color);
              gfx->setTextSize(1);
              gfx->print(c);
            }
          }
          
          matrixDrops[col]++;
          if(matrixDrops[col] > 180) { // Reset when off bottom
            matrixDrops[col] = random(-100, -10);
          }
        }
        lastMatrixDraw = millis();
      }
      
      // Draw stable clock at top - only redraw when time actually changes
      char currentTimeStr[10];
      sprintf(currentTimeStr, "%02d:%02d:%02d", hours, minutes, seconds);
      
      if(strcmp(currentTimeStr, lastTimeStr) != 0) {
        // Clear only the clock area
        gfx->fillRect(0, 0, 320, 60, BLACK);
        
        // Draw the clock in green at top
        gfx->setFont(&FreeMonoBold18pt7b);
        gfx->setTextColor(GREEN);
        gfx->setCursor(80, 40);
        gfx->print(currentTimeStr);
        
        strcpy(lastTimeStr, currentTimeStr);
      }
      break;
    }
      
    case 2: { // WAVE - Multicolored waving clock with proper colons and 12/24H
      gfx->fillScreen(BLACK);
      waveOffset += 0.15; // Wave speed
      
      // Draw decorative border in wave colors
      gfx->drawRect(10, 10, 300, 220, BLUE);   // Main border in blue
      gfx->drawRect(12, 12, 296, 216, GREEN);  // Inner border in green
      
      gfx->setFont(&FreeMonoBold18pt7b);
      
      if(is24Hour) {
        // 24-hour format
        char hourStr[3], minStr[3], secStr[3];
        sprintf(hourStr, "%02d", hours);
        sprintf(minStr, "%02d", minutes);  
        sprintf(secStr, "%02d", seconds);
        
        // Hours - Red with wave
        float hour1Wave = sin(waveOffset) * 25;
        float hour2Wave = sin(waveOffset + 0.3) * 25;
        gfx->setTextColor(RED);
        gfx->setCursor(50, 120 + hour1Wave);
        gfx->print(hourStr[0]);
        gfx->setCursor(75, 120 + hour2Wave);
        gfx->print(hourStr[1]);
        
        // First colon - White
        gfx->setTextColor(WHITE);
        gfx->setCursor(100, 120 + sin(waveOffset + 0.6) * 25);
        gfx->print(":");
        
        // Minutes - Green with wave
        float min1Wave = sin(waveOffset + 1.0) * 25;
        float min2Wave = sin(waveOffset + 1.3) * 25;
        gfx->setTextColor(GREEN);
        gfx->setCursor(125, 120 + min1Wave);
        gfx->print(minStr[0]);
        gfx->setCursor(150, 120 + min2Wave);
        gfx->print(minStr[1]);
        
        // Second colon - White
        gfx->setTextColor(WHITE);
        gfx->setCursor(175, 120 + sin(waveOffset + 1.6) * 25);
        gfx->print(":");
        
        // Seconds - Blue with wave
        float sec1Wave = sin(waveOffset + 2.0) * 25;
        float sec2Wave = sin(waveOffset + 2.3) * 25;
        gfx->setTextColor(BLUE);
        gfx->setCursor(200, 120 + sec1Wave);
        gfx->print(secStr[0]);
        gfx->setCursor(225, 120 + sec2Wave);
        gfx->print(secStr[1]);
        
      } else {
        // 12-hour format with AM/PM
        int displayHour = hours;
        const char* ampm = (hours < 12) ? "AM" : "PM";
        if(displayHour == 0) displayHour = 12;
        else if(displayHour > 12) displayHour -= 12;
        
        char hourStr[3], minStr[3], secStr[3];
        sprintf(hourStr, "%2d", displayHour);
        sprintf(minStr, "%02d", minutes);  
        sprintf(secStr, "%02d", seconds);
        
        // Hours - Red with wave (adjusted for 12h format)
        float hour1Wave = sin(waveOffset) * 25;
        float hour2Wave = sin(waveOffset + 0.3) * 25;
        gfx->setTextColor(RED);
        if(displayHour >= 10) {
          gfx->setCursor(30, 120 + hour1Wave);
          gfx->print(hourStr[0]);
          gfx->setCursor(55, 120 + hour2Wave);
          gfx->print(hourStr[1]);
        } else {
          gfx->setCursor(55, 120 + hour2Wave);
          gfx->print(hourStr[1]);
        }
        
        // First colon - White
        gfx->setTextColor(WHITE);
        gfx->setCursor(80, 120 + sin(waveOffset + 0.6) * 25);
        gfx->print(":");
        
        // Minutes - Green with wave
        float min1Wave = sin(waveOffset + 1.0) * 25;
        float min2Wave = sin(waveOffset + 1.3) * 25;
        gfx->setTextColor(GREEN);
        gfx->setCursor(105, 120 + min1Wave);
        gfx->print(minStr[0]);
        gfx->setCursor(130, 120 + min2Wave);
        gfx->print(minStr[1]);
        
        // Second colon - White
        gfx->setTextColor(WHITE);
        gfx->setCursor(155, 120 + sin(waveOffset + 1.6) * 25);
        gfx->print(":");
        
        // Seconds - Blue with wave
        float sec1Wave = sin(waveOffset + 2.0) * 25;
        float sec2Wave = sin(waveOffset + 2.3) * 25;
        gfx->setTextColor(BLUE);
        gfx->setCursor(180, 120 + sec1Wave);
        gfx->print(secStr[0]);
        gfx->setCursor(205, 120 + sec2Wave);
        gfx->print(secStr[1]);
        
        // AM/PM - Yellow with wave
        gfx->setTextColor(YELLOW);
        gfx->setCursor(240, 120 + sin(waveOffset + 2.6) * 25);
        gfx->print(ampm);
      }
      
      // Add title
      gfx->setFont();
      gfx->setTextSize(1);
      gfx->setTextColor(YELLOW);
      gfx->setCursor(10, 10);
      gfx->print("WAVE MODE");
      break;
    }
      
    case 3: { // MELTING - Salvador Dali meets LCD display
      gfx->fillScreen(BLACK);
      
      // Draw decorative border in melting colors (warm tones)
      gfx->drawRect(10, 10, 300, 220, 0xF800);  // Red outer border
      gfx->drawRect(12, 12, 296, 216, 0xFD20);  // Orange inner border
      
      // Get time components for individual digit melting
      char timeStr[15];
      if(is24Hour) {
        sprintf(timeStr, "%02d:%02d:%02d", hours, minutes, seconds);
      } else {
        int displayHour = hours;
        const char* ampm = (hours < 12) ? "AM" : "PM";
        if(displayHour == 0) displayHour = 12;
        else if(displayHour > 12) displayHour -= 12;
        sprintf(timeStr, "%2d:%02d:%02d %s", displayHour, minutes, seconds, ampm);
      }
      
      gfx->setFont(&FreeMonoBold18pt7b);
      
      // Heat wobble effect - whole time display wobbles in hot air
      float heatWobble = sin(animTime * 3.0) * 2 + cos(animTime * 2.3) * 1.5;
      int baseX = is24Hour ? 80 : 60;
      int baseY = 120;
      
      // Draw the time with heat distortion and melting colors
      // Use amber → orange → red gradient based on "heat"
      float heat = (sin(animTime * 0.8) + 1.0) / 2.0; // 0-1 heat level
      
      int meltColor;
      if(heat < 0.3) {
        meltColor = 0xFFE0; // Yellow/Amber
      } else if(heat < 0.7) {
        meltColor = 0xFD20; // Orange  
      } else {
        meltColor = 0xF800; // Red
      }
      
      // Draw main time with heat wobble
      gfx->setTextColor(meltColor);
      gfx->setCursor(baseX + heatWobble, baseY);
      gfx->print(timeStr);
      
      // Bottom sag effect - draw drooping pixels below digits
      for(int x = baseX; x < baseX + (is24Hour ? 160 : 200); x += 4) {
        for(int sagLine = 0; sagLine < 8; sagLine++) {
          if(random(0, 100) < 15) { // 15% chance for drip
            int startY = baseY + 15; // Start below digit baseline
            int endY = startY + random(8, 25); // Random drip length
            
            // Dripping color - darker as it goes down
            int dripBrightness = 255 - (sagLine * 25);
            if(dripBrightness < 50) dripBrightness = 50;
            
            int dripColor;
            if(heat < 0.5) {
              dripColor = ((dripBrightness >> 3) << 11) | ((dripBrightness >> 2) << 5); // Orange-ish
            } else {
              dripColor = ((dripBrightness >> 3) << 11); // Red-ish
            }
            
            // Draw the drip line
            for(int y = startY; y < endY && y < 230; y++) {
              if(random(0, 100) < 80) { // 80% opacity for realistic drips
                gfx->drawPixel(x + random(-1, 2), y, dripColor);
              }
            }
          }
        }
      }
      
      // Stretch drips from random bottom pixels
      static int dripPositions[10];
      static int dripLengths[10];
      static bool dripsInit = false;
      
      if(!dripsInit) {
        for(int i = 0; i < 10; i++) {
          dripPositions[i] = baseX + random(0, 160);
          dripLengths[i] = random(5, 20);
        }
        dripsInit = true;
      }
      
      // Update and draw stretch drips
      for(int i = 0; i < 10; i++) {
        dripLengths[i] += random(0, 2); // Slowly grow
        if(dripLengths[i] > 50) {
          // Reset drip
          dripPositions[i] = baseX + random(0, 160);
          dripLengths[i] = random(5, 15);
        }
        
        // Draw the stretch drip
        for(int d = 0; d < dripLengths[i]; d++) {
          int y = baseY + 20 + d;
          if(y < 240) {
            int alpha = 255 - (d * 8); // Fade as it drips
            if(alpha > 0) {
              int dripColor = ((alpha >> 4) << 11) | ((alpha >> 5) << 5); // Fading orange
              gfx->drawPixel(dripPositions[i], y, dripColor);
            }
          }
        }
      }
      
      // Add title
      gfx->setFont();
      gfx->setTextSize(1);
      gfx->setTextColor(YELLOW);
      gfx->setCursor(10, 10);
      gfx->print("MELTING");
      break;
    }
      
    case 4: { // DIGITAL - Multicolored glitch with morphing symbols
      gfx->fillScreen(BLACK);
      
      // Draw decorative border in digital/tech colors
      gfx->drawRect(10, 10, 300, 220, CYAN);     // Cyan outer border
      gfx->drawRect(12, 12, 296, 216, MAGENTA);  // Magenta inner border
      
      // Get time string
      char timeStr[15];
      if(is24Hour) {
        sprintf(timeStr, "%02d:%02d:%02d", hours, minutes, seconds);
      } else {
        int displayHour = hours;
        const char* ampm = (hours < 12) ? "AM" : "PM";
        if(displayHour == 0) displayHour = 12;
        else if(displayHour > 12) displayHour -= 12;
        sprintf(timeStr, "%2d:%02d:%02d %s", displayHour, minutes, seconds, ampm);
      }
      
      // Digital corruption symbols
      char glitchChars[] = "!@#$%^&*()_+=[]{}|\\:;\"'<>?,./~`";
      
      gfx->setFont(&FreeMonoBold18pt7b);
      int baseX = is24Hour ? 80 : 60;
      int baseY = 120;
      
      // Draw each character with potential corruption
      for(int i = 0; i < strlen(timeStr); i++) {
        char currentChar = timeStr[i];
        int charX = baseX + (i * 20);
        
        // Random chance to corrupt this character
        if(random(0, 100) < 15) { // 15% corruption chance
          currentChar = glitchChars[random(0, strlen(glitchChars))];
        }
        
        // Random multicolored digital effects
        int glitchColor;
        int colorRand = random(0, 6);
        switch(colorRand) {
          case 0: glitchColor = CYAN; break;
          case 1: glitchColor = MAGENTA; break;
          case 2: glitchColor = YELLOW; break;
          case 3: glitchColor = GREEN; break;
          case 4: glitchColor = RED; break;
          default: glitchColor = WHITE; break;
        }
        
        // Random vertical offset for glitch effect
        int glitchY = baseY + random(-3, 4);
        
        // Occasionally double the character for corruption
        if(random(0, 100) < 8) {
          gfx->setTextColor(RED);
          gfx->setCursor(charX + random(-2, 3), glitchY + random(-2, 3));
          gfx->print(currentChar);
        }
        
        // Draw main character
        gfx->setTextColor(glitchColor);
        gfx->setCursor(charX, glitchY);
        gfx->print(currentChar);
        
        // Random noise pixels around digits
        if(random(0, 100) < 20) {
          for(int n = 0; n < 5; n++) {
            int noiseX = charX + random(-5, 25);
            int noiseY = glitchY + random(-10, 10);
            int noiseColor = random(0, 65536); // Random RGB565 color
            gfx->drawPixel(noiseX, noiseY, noiseColor);
          }
        }
      }
      
      // Add scan lines for digital effect
      for(int y = 100; y < 140; y += 4) {
        if(random(0, 100) < 30) {
          gfx->drawLine(baseX - 10, y, baseX + 200, y, 0x2104); // Dark scan line
        }
      }
      
      // Add title
      gfx->setFont();
      gfx->setTextSize(1);
      gfx->setTextColor(CYAN);
      gfx->setCursor(10, 10);
      gfx->print("DIGITAL");
      break;
    }
      
    case 5: { // ANALOG - Traditional clock face with thick colored hands
      gfx->fillScreen(BLACK);
      
      // Draw decorative border in classic clock colors
      gfx->drawRect(10, 10, 300, 220, WHITE);     // White outer border
      gfx->drawRect(12, 12, 296, 216, YELLOW);    // Yellow inner border
      
      int centerX = 160;
      int centerY = 120;
      int radius = 70;
      
      // Draw thick clock face circle
      for(int i = 0; i < 3; i++) {
        gfx->drawCircle(centerX, centerY, radius - i, WHITE);
      }
      
      // Draw hour markers with thick lines
      for(int i = 0; i < 12; i++) {
        float angle = (i * 30 - 90) * PI / 180;
        int x1 = centerX + cos(angle) * (radius - 10);
        int y1 = centerY + sin(angle) * (radius - 10);
        int x2 = centerX + cos(angle) * (radius - 5);
        int y2 = centerY + sin(angle) * (radius - 5);
        
        // Draw thick hour markers
        for(int t = -1; t <= 1; t++) {
          for(int s = -1; s <= 1; s++) {
            gfx->drawLine(x1 + t, y1 + s, x2 + t, y2 + s, CYAN);
          }
        }
      }
      
      // Calculate hand angles (convert to 12-hour for analog display)
      int analogHour = hours % 12;
      float hourAngle = ((analogHour * 30) + (minutes * 0.5) - 90) * PI / 180;
      float minAngle = ((minutes * 6) - 90) * PI / 180;
      float secAngle = ((seconds * 6) - 90) * PI / 180;
      
      // Draw THICK hour hand (RED)
      int hourX = centerX + cos(hourAngle) * 35;
      int hourY = centerY + sin(hourAngle) * 35;
      for(int t = -2; t <= 2; t++) {
        for(int s = -2; s <= 2; s++) {
          gfx->drawLine(centerX + t, centerY + s, hourX + t, hourY + s, RED);
        }
      }
      
      // Draw THICK minute hand (GREEN)
      int minX = centerX + cos(minAngle) * 55;
      int minY = centerY + sin(minAngle) * 55;
      for(int t = -1; t <= 1; t++) {
        for(int s = -1; s <= 1; s++) {
          gfx->drawLine(centerX + t, centerY + s, minX + t, minY + s, GREEN);
        }
      }
      
      // Draw THICK second hand (YELLOW)
      int secX = centerX + cos(secAngle) * 60;
      int secY = centerY + sin(secAngle) * 60;
      for(int t = 0; t <= 0; t++) {  // Slightly thinner than others
        gfx->drawLine(centerX + t, centerY + t, secX + t, secY + t, YELLOW);
        gfx->drawLine(centerX + t + 1, centerY + t, secX + t + 1, secY + t, YELLOW);
      }
      
      // Draw thick center dot
      gfx->fillCircle(centerX, centerY, 4, WHITE);
      
      // Add digital time at bottom for reference
      gfx->setFont();
      gfx->setTextSize(1);
      gfx->setTextColor(WHITE);
      char digitalTime[12];
      if(is24Hour) {
        sprintf(digitalTime, "%02d:%02d:%02d", hours, minutes, seconds);
      } else {
        int displayHour = hours;
        const char* ampm = (hours < 12) ? "AM" : "PM";
        if(displayHour == 0) displayHour = 12;
        else if(displayHour > 12) displayHour -= 12;
        sprintf(digitalTime, "%2d:%02d:%02d %s", displayHour, minutes, seconds, ampm);
      }
      gfx->setCursor(is24Hour ? 125 : 110, 210);
      gfx->print(digitalTime);
      
      // Add title
      gfx->setTextColor(CYAN);
      gfx->setCursor(10, 10);
      gfx->print("ANALOG");
      break;
    }
      
    case 6: { // BOUNCING - Hours, minutes, seconds, colons bounce as units
      gfx->fillScreen(BLACK);
      
      // Draw decorative border in bouncing theme
      gfx->drawRect(10, 10, 300, 220, GREEN);     // Green outer border
      gfx->drawRect(12, 12, 296, 216, YELLOW);    // Yellow inner border
      
      // Initialize bouncing physics if not done - 5 components: HH MM SS : : (and AM/PM)
      static bool bounceInit = false;
      static float bounceX[5], bounceY[5];  // Positions for HH, :, MM, :, SS
      static float velX[5], velY[5];        // Velocities 
      
      if(!bounceInit) {
        bounceX[0] = 60;  // Hours position
        bounceX[1] = 110; // First colon
        bounceX[2] = 130; // Minutes position  
        bounceX[3] = 180; // Second colon
        bounceX[4] = 200; // Seconds position
        
        for(int i = 0; i < 5; i++) {
          bounceY[i] = 120;
          velX[i] = random(-3, 4) * 0.5; // Random horizontal velocity
          velY[i] = random(-3, 4) * 0.5; // Random vertical velocity
        }
        bounceInit = true;
      }
      
      // Get time components
      int displayHour = hours;
      const char* ampm = "";
      if(!is24Hour) {
        ampm = (hours < 12) ? "AM" : "PM";
        if(displayHour == 0) displayHour = 12;
        else if(displayHour > 12) displayHour -= 12;
      }
      
      char timeComponents[5][4];
      if(is24Hour) {
        sprintf(timeComponents[0], "%02d", displayHour);  // Hours
      } else {
        sprintf(timeComponents[0], "%2d", displayHour);   // Hours (no leading zero in 12H)
      }
      sprintf(timeComponents[1], ":");                     // Colon 1
      sprintf(timeComponents[2], "%02d", minutes);         // Minutes
      sprintf(timeComponents[3], ":");                     // Colon 2
      sprintf(timeComponents[4], "%02d", seconds);         // Seconds
      
      int colors[5] = {RED, WHITE, GREEN, WHITE, BLUE};
      
      gfx->setFont(&FreeMonoBold18pt7b);
      
      // Update physics for each component
      for(int i = 0; i < 5; i++) {
        // Update position with velocity
        bounceX[i] += velX[i];
        bounceY[i] += velY[i];
        
        // Bounce off walls (maintain momentum)
        if(bounceX[i] <= 20) {
          bounceX[i] = 20;
          velX[i] = -velX[i];  // Reverse X velocity
        }
        if(bounceX[i] >= 270) {  // Account for text width
          bounceX[i] = 270;
          velX[i] = -velX[i];  // Reverse X velocity
        }
        if(bounceY[i] <= 50) {
          bounceY[i] = 50;
          velY[i] = -velY[i];  // Reverse Y velocity
        }
        if(bounceY[i] >= 190) {
          bounceY[i] = 190;
          velY[i] = -velY[i];  // Reverse Y velocity
        }
        
        // Add slight random variation to keep it interesting
        if(random(0, 100) < 2) {
          velX[i] += random(-1, 2) * 0.1;
          velY[i] += random(-1, 2) * 0.1;
        }
        
        // Limit maximum velocity to prevent going too fast
        if(velX[i] > 4) velX[i] = 4;
        if(velX[i] < -4) velX[i] = -4;
        if(velY[i] > 4) velY[i] = 4;
        if(velY[i] < -4) velY[i] = -4;
        
        // Draw the bouncing component
        gfx->setTextColor(colors[i]);
        gfx->setCursor(bounceX[i], bounceY[i]);
        gfx->print(timeComponents[i]);
      }
      
      // Add bouncing AM/PM if in 12H mode
      if(!is24Hour) {
        static float ampmX = 250, ampmY = 100;
        static float ampmVelX = 1.5, ampmVelY = -1.2;
        
        // Update AM/PM position
        ampmX += ampmVelX;
        ampmY += ampmVelY;
        
        // Bounce AM/PM off walls
        if(ampmX <= 20) {
          ampmX = 20;
          ampmVelX = -ampmVelX;
        }
        if(ampmX >= 280) {
          ampmX = 280;
          ampmVelX = -ampmVelX;
        }
        if(ampmY <= 50) {
          ampmY = 50;
          ampmVelY = -ampmVelY;
        }
        if(ampmY >= 190) {
          ampmY = 190;
          ampmVelY = -ampmVelY;
        }
        
        // Draw bouncing AM/PM
        gfx->setTextColor(MAGENTA);
        gfx->setCursor(ampmX, ampmY);
        gfx->print(ampm);
      }
      
      // Add title
      gfx->setFont();
      gfx->setTextSize(1);
      gfx->setTextColor(CYAN);
      gfx->setCursor(10, 10);
      gfx->print("BOUNCING");
      break;
    }
      
    case 7: { // FIREWORKS - Numbers randomly explode into particles
      gfx->fillScreen(BLACK);
      
      // Draw decorative border in fireworks theme
      gfx->drawRect(10, 10, 300, 220, YELLOW);    // Yellow outer border
      gfx->drawRect(12, 12, 296, 216, RED);       // Red inner border
      
      // Initialize fireworks system
      static bool fireworksInit = false;
      static unsigned long nextExplosion[6];  // When each component should explode
      static bool isExploding[6];             // Which components are exploding
      static int explosionTimer[6];           // How long explosion has been active
      static int particleX[6][15], particleY[6][15]; // Particle positions
      static int particleVelX[6][15], particleVelY[6][15]; // Particle velocities
      static int particleColors[6][15];       // Particle colors
      
      if(!fireworksInit) {
        unsigned long now = millis();
        for(int i = 0; i < 6; i++) {
          nextExplosion[i] = now + random(5000, 30000); // 5-30 seconds
          isExploding[i] = false;
          explosionTimer[i] = 0;
        }
        fireworksInit = true;
      }
      
      // Get time components
      int displayHour = hours;
      const char* ampm = "";
      if(!is24Hour) {
        ampm = (hours < 12) ? "AM" : "PM";
        if(displayHour == 0) displayHour = 12;
        else if(displayHour > 12) displayHour -= 12;
      }
      
      char timeComponents[6][4];
      if(is24Hour) {
        sprintf(timeComponents[0], "%02d", displayHour);
      } else {
        sprintf(timeComponents[0], "%2d", displayHour);
      }
      sprintf(timeComponents[1], ":");
      sprintf(timeComponents[2], "%02d", minutes);
      sprintf(timeComponents[3], ":");
      sprintf(timeComponents[4], "%02d", seconds);
      sprintf(timeComponents[5], is24Hour ? "" : ampm);
      
      int positions[6][2] = {{60, 120}, {110, 120}, {130, 120}, {180, 120}, {200, 120}, {250, 120}};
      int colors[6] = {RED, WHITE, GREEN, WHITE, BLUE, MAGENTA};
      
      unsigned long now = millis();
      
      // Check for new explosions and update existing ones
      for(int i = 0; i < 6; i++) {
        if(!is24Hour && i == 5 && strlen(ampm) == 0) continue; // Skip AM/PM in 24H mode
        
        // Check if it's time to explode
        if(!isExploding[i] && now >= nextExplosion[i]) {
          isExploding[i] = true;
          explosionTimer[i] = 0;
          
          // Create particles at component position
          for(int p = 0; p < 15; p++) {
            particleX[i][p] = positions[i][0] + random(-5, 25);
            particleY[i][p] = positions[i][1] + random(-10, 10);
            particleVelX[i][p] = random(-6, 7);
            particleVelY[i][p] = random(-6, 7);
            particleColors[i][p] = random(0, 65536); // Random bright color
          }
        }
        
        // Update explosion
        if(isExploding[i]) {
          explosionTimer[i]++;
          
          // Update and draw particles
          for(int p = 0; p < 15; p++) {
            particleX[i][p] += particleVelX[i][p];
            particleY[i][p] += particleVelY[i][p];
            particleVelY[i][p] += 1; // Gravity
            
            // Draw particle if still visible
            if(explosionTimer[i] < 40 && particleY[i][p] < 230) {
              gfx->drawPixel(particleX[i][p], particleY[i][p], particleColors[i][p]);
            }
          }
          
          // End explosion after 40 frames
          if(explosionTimer[i] > 40) {
            isExploding[i] = false;
            nextExplosion[i] = now + random(5000, 30000); // Next explosion in 5-30 seconds
          }
        } else {
          // Draw normal time component when not exploding
          gfx->setFont(&FreeMonoBold18pt7b);
          gfx->setTextColor(colors[i]);
          gfx->setCursor(positions[i][0], positions[i][1]);
          gfx->print(timeComponents[i]);
        }
      }
      
      // Add title
      gfx->setFont();
      gfx->setTextSize(1);
      gfx->setTextColor(YELLOW);
      gfx->setCursor(10, 10);
      gfx->print("FIREWORKS");
      break;
    }
      
    case 8: { // SHADOW - Numbers drift, shadow lags behind smoothly (no border)
      static bool shadowInit = false;
      static float numberX, numberY;
      static float shadowX, shadowY;
      static float driftAngle = 0;
      
      if(!shadowInit) {
        gfx->fillScreen(BLACK);
        
        // Initialize positions properly centered
        numberX = is24Hour ? 80 : 60;
        numberY = 120;
        shadowX = numberX;
        shadowY = numberY;
        
        // Add title only - no border to avoid holes
        gfx->setFont();
        gfx->setTextSize(1);
        gfx->setTextColor(0xFD20);
        gfx->setCursor(10, 10);
        gfx->print("SHADOW");
        
        shadowInit = true;
      }
      
      // Smooth number drift in small circle
      driftAngle += 0.01; // Very slow drift
      float centerX = is24Hour ? 80 : 60;
      float targetX = centerX + cos(driftAngle) * 15;
      float targetY = 120 + sin(driftAngle) * 8;
      
      // Move numbers toward target smoothly
      numberX += (targetX - numberX) * 0.02;
      numberY += (targetY - numberY) * 0.02; 
      
      // Shadow lags behind numbers
      shadowX += (numberX - shadowX) * 0.01; // Half the speed
      shadowY += (numberY - shadowY) * 0.01;
      
      // Clear area around old positions - no border to worry about
      int clearX = max(5, (int)shadowX - 20);
      int clearY = max(30, (int)shadowY - 35);
      int clearW = min(290, 315 - clearX);
      int clearH = min(70, 235 - clearY);
      gfx->fillRect(clearX, clearY, clearW, clearH, BLACK);
      
      gfx->setFont(&FreeMonoBold18pt7b);
      
      // Get time string with AM/PM
      char timeStr[15];
      if(is24Hour) {
        sprintf(timeStr, "%02d:%02d:%02d", hours, minutes, seconds);
      } else {
        int displayHour = hours;
        const char* ampm = (hours < 12) ? "AM" : "PM";
        if(displayHour == 0) displayHour = 12;
        else if(displayHour > 12) displayHour -= 12;
        sprintf(timeStr, "%2d:%02d:%02d %s", displayHour, minutes, seconds, ampm);
      }
      
      // Draw shadow first
      gfx->setTextColor(0x2104); // Dark shadow
      gfx->setCursor((int)shadowX, (int)shadowY);
      gfx->print(timeStr);
      
      // Draw main numbers on top
      gfx->setTextColor(0xFD20); // Bright orange
      gfx->setCursor((int)numberX, (int)numberY);
      gfx->print(timeStr);
      
      break;
    }
      
    case 9: { // NEON - Proper neon glow effect
      gfx->fillScreen(BLACK); // Full clear to prevent artifacts
      
      // Draw matching neon border
      gfx->drawRect(10, 10, 300, 220, 0x0218);   // Medium blue outer border
      gfx->drawRect(12, 12, 296, 216, 0x07FF);   // Bright cyan inner border
      
      // Center the clock properly - AM/PM handled in drawTimeString
      drawTimeString(95, 120, 0x07FF, false, true);
      break;
    }
      
    case 10: { // GHOST - Multiple color fade trails
      // Clear screen only once
      static bool ghostInit = false;
      if(!ghostInit) {
        gfx->fillScreen(BLACK);
        ghostInit = true;
      }
      
      // Very light fade - just darken a few pixels
      for(int i = 0; i < 500; i++) {
        int x = random(320);
        int y = random(240);
        gfx->drawPixel(x, y, 0x0841); // Light fade
      }
      
      // Add movement
      float jitterX = sin(animTime * 2.1) * 3;
      float jitterY = cos(animTime * 1.7) * 2;
      
      // Draw multiple copies in fading colors
      drawTimeString(80 + jitterX - 6, 120 + jitterY - 3, 0x0210); // Dark cyan ghost
      drawTimeString(80 + jitterX - 3, 120 + jitterY - 1, 0x0318); // Medium cyan ghost  
      drawTimeString(80 + jitterX, 120 + jitterY, 0x07FF); // Bright cyan current
      break;
    }
      
    case 11: { // ORBIT - Hours, minutes, seconds orbit around AM/PM
      gfx->fillScreen(BLACK);
      
      // Draw decorative border in orbit theme
      gfx->drawRect(10, 10, 300, 220, YELLOW);    // Yellow outer border
      gfx->drawRect(12, 12, 296, 216, WHITE);     // White inner border
      
      // Update orbit angles for each group (HH, MM, SS)
      static float groupAngles[3] = {0, 2.1, 4.2}; // Start at different positions
      for(int i = 0; i < 3; i++) {
        groupAngles[i] += 0.05 + i * 0.01; // Different speeds
      }
      
      int centerX = 160;
      int centerY = 120;
      int radius = 70;
      
      // Get AM/PM for center
      const char* ampm = is24Hour ? "24" : ((hours < 12) ? "AM" : "PM");
      
      // Draw AM/PM in center
      gfx->setFont(&FreeMonoBold18pt7b);
      gfx->setTextColor(YELLOW);
      gfx->setCursor(centerX - 15, centerY + 5);
      gfx->print(ampm);
      
      // Create time groups
      char timeGroups[3][3];
      sprintf(timeGroups[0], "%02d", hours); // Hours
      sprintf(timeGroups[1], "%02d", minutes); // Minutes  
      sprintf(timeGroups[2], "%02d", seconds); // Seconds
      
      int colors[3] = {RED, GREEN, CYAN}; // Different colors for each group
      
      // Draw each group orbiting around AM/PM
      for(int group = 0; group < 3; group++) {
        int groupX = centerX + cos(groupAngles[group]) * radius;
        int groupY = centerY + sin(groupAngles[group]) * radius;
        
        gfx->setTextColor(colors[group]);
        gfx->setCursor(groupX - 15, groupY + 5);
        gfx->print(timeGroups[group]);
      }
      
      break;
    }
    case 12: { // MAGNETIC - Readable time with collision bumping
      gfx->fillScreen(BLACK);
      
      // Draw decorative border in magnetic theme
      gfx->drawRect(10, 10, 300, 220, BLUE);     // Blue outer border
      gfx->drawRect(12, 12, 296, 216, CYAN);     // Cyan inner border
      
      // Magnetic simulation for time groups
      static float groupX[3] = {80, 160, 240}; // Base positions for HH:MM:SS
      static float groupY[3] = {120, 120, 120};
      static float velX[3] = {0, 0, 0};
      static float velY[3] = {0, 0, 0};
      static float magneticTime = 0;
      
      magneticTime += 0.05; // Slightly faster for more action
      
      // Oscillating magnetic force
      float magneticStrength = sin(magneticTime) * 2.0; // Bit stronger
      
      // Apply magnetic forces between the 3 time groups
      for(int i = 0; i < 3; i++) {
        float forceX = 0, forceY = 0;
        
        for(int j = 0; j < 3; j++) {
          if(i != j) {
            float dx = groupX[j] - groupX[i];
            float dy = groupY[j] - groupY[i];
            float distance = sqrt(dx*dx + dy*dy);
            
            // Collision detection - if too close, bounce apart
            if(distance < 25) {
              float bounceForce = 15.0 / distance;
              forceX -= bounceForce * dx / distance; // Push away
              forceY -= bounceForce * dy / distance;
            }
            // Magnetic attraction/repulsion at medium distance
            else if(distance > 30 && distance < 150) {
              float force = magneticStrength / distance * 100;
              forceX += force * dx / distance;
              forceY += force * dy / distance;
            }
          }
        }
        
        // Apply forces
        velX[i] += forceX * 0.04;
        velY[i] += forceY * 0.04;
        velX[i] *= 0.94; // Some damping
        velY[i] *= 0.94;
        
        // Update positions
        groupX[i] += velX[i];
        groupY[i] += velY[i];
        
        // Keep readable positions on screen with bounce
        if(groupX[i] < 40) { groupX[i] = 40; velX[i] *= -0.6; }
        if(groupX[i] > 280) { groupX[i] = 280; velX[i] *= -0.6; }
        if(groupY[i] < 70) { groupY[i] = 70; velY[i] *= -0.6; }
        if(groupY[i] > 170) { groupY[i] = 170; velY[i] *= -0.6; }
      }
      
      // Create readable time groups
      char timeGroups[3][3];
      sprintf(timeGroups[0], "%02d", hours);
      sprintf(timeGroups[1], "%02d", minutes);  
      sprintf(timeGroups[2], "%02d", seconds);
      
      int colors[3] = {RED, GREEN, CYAN};
      
      // Draw time groups at magnetic positions
      gfx->setFont(&FreeMonoBold18pt7b);
      for(int i = 0; i < 3; i++) {
        gfx->setTextColor(colors[i]);
        gfx->setCursor(groupX[i] - 15, groupY[i]);
        gfx->print(timeGroups[i]);
      }
      
      // Draw colons between groups
      gfx->setTextColor(WHITE);
      gfx->setCursor((groupX[0] + groupX[1]) / 2 - 5, (groupY[0] + groupY[1]) / 2);
      gfx->print(":");
      gfx->setCursor((groupX[1] + groupX[2]) / 2 - 5, (groupY[1] + groupY[2]) / 2);
      gfx->print(":");
      
      break;
    }
    case 13: { // RAIN - Heavy rainfall over entire screen
      gfx->fillScreen(BLACK);
      
      // Draw decorative border in rain theme  
      gfx->drawRect(10, 10, 300, 220, BLUE);      // Blue outer border
      gfx->drawRect(12, 12, 296, 216, CYAN);      // Cyan inner border
      
      // Heavy rain over entire screen
      for(int i = 0; i < 25; i++) { // More rain drops
        if(random(0, 100) < 60) { // Higher chance of rain
          int x = random(0, 320);
          int y = random(0, 240); // Full screen height
          int length = random(8, 20); // Longer drops
          
          // Different shades of blue/cyan for depth
          int rainColors[] = {0x001F, 0x0318, 0x07FF}; // Dark blue, medium blue, cyan
          int colorIndex = random(0, 3);
          
          gfx->drawLine(x, y, x + 1, y + length, rainColors[colorIndex]); // Slightly diagonal
        }
      }
      
      // Draw readable time in bright yellow - complements the blue rain
      drawTimeString(80, 120, YELLOW);
      break;
    }
    case 14: { // BROKEN - Random segments missing from digits
      gfx->fillScreen(BLACK);
      
      // Draw decorative border in broken theme
      gfx->drawRect(10, 10, 300, 220, RED);       // Red outer border
      gfx->drawRect(12, 12, 296, 216, YELLOW);    // Yellow inner border
      
      // Randomly break and repair segments
      static unsigned long lastBreakTime = 0;
      if(millis() - lastBreakTime > 200) { // Every 200ms
        // Break some segments
        if(random(0, 100) < 30) {
          int digit = random(0, 6);
          int segment = random(0, 7);
          brokenSegments[digit][segment] = true;
        }
        
        // Repair some segments
        if(random(0, 100) < 20) {
          int digit = random(0, 6);
          int segment = random(0, 7);
          brokenSegments[digit][segment] = false;
        }
        
        lastBreakTime = millis();
      }
      
      // Draw time with broken segment effect using pixel manipulation
      gfx->setFont(&FreeMonoBold18pt7b);
      char timeStr[15];
      if(is24Hour) {
        sprintf(timeStr, "%02d:%02d:%02d", hours, minutes, seconds);
      } else {
        int displayHour = hours;
        if(displayHour == 0) displayHour = 12;
        else if(displayHour > 12) displayHour -= 12;
        sprintf(timeStr, "%2d:%02d:%02d", displayHour, minutes, seconds);
      }
      
      // Draw the text normally first
      gfx->setTextColor(GREEN);
      gfx->setCursor(80, 120);
      gfx->print(timeStr);
      
      // Then randomly "break" parts by drawing black rectangles over segments
      for(int i = 0; i < 6; i++) {
        int charX = 80 + i * 25; // Character positions
        int charY = 105;         // Top of character area
        
        // Break different segments of each character
        for(int seg = 0; seg < 7; seg++) {
          if(brokenSegments[i][seg]) {
            // Draw black rectangles to simulate broken segments
            switch(seg) {
              case 0: gfx->fillRect(charX + 2, charY, 15, 3, BLACK); break;        // Top
              case 1: gfx->fillRect(charX + 15, charY + 2, 3, 8, BLACK); break;    // Top right
              case 2: gfx->fillRect(charX + 15, charY + 12, 3, 8, BLACK); break;   // Bottom right  
              case 3: gfx->fillRect(charX + 2, charY + 18, 15, 3, BLACK); break;   // Bottom
              case 4: gfx->fillRect(charX, charY + 12, 3, 8, BLACK); break;        // Bottom left
              case 5: gfx->fillRect(charX, charY + 2, 3, 8, BLACK); break;         // Top left
              case 6: gfx->fillRect(charX + 2, charY + 9, 15, 3, BLACK); break;    // Middle
            }
          }
        }
      }
      
      // Draw AM/PM for 12-hour mode
      if(!is24Hour) {
        const char* ampm = (hours < 12) ? "AM" : "PM";
        gfx->setTextColor(GREEN);
        gfx->setCursor(260, 120);
        gfx->print(ampm);
      }
      
      break;
    }
    case 15: { // WAVES - Clock at top, 6 sine waves below
      gfx->fillScreen(BLACK);
      
      // Draw time at top with rainbow colors to match waves
      gfx->setFont(&FreeMonoBold18pt7b);
      char timeStr[15];
      if(is24Hour) {
        sprintf(timeStr, "%02d:%02d:%02d", hours, minutes, seconds);
      } else {
        int displayHour = hours;
        if(displayHour == 0) displayHour = 12;
        else if(displayHour > 12) displayHour -= 12;
        sprintf(timeStr, "%2d:%02d:%02d", displayHour, minutes, seconds);
      }
      
      // Draw each character in different colors to match the waves
      int charColors[8] = {RED, GREEN, BLUE, CYAN, YELLOW, 0xF81F, WHITE, RED}; // Match wave colors
      int charX = 80;
      for(int i = 0; i < strlen(timeStr); i++) {
        gfx->setTextColor(charColors[i % 6]); // Cycle through wave colors
        gfx->setCursor(charX, 50);
        gfx->print(timeStr[i]);
        charX += 20; // Space characters
      }
      
      // Draw AM/PM for 12-hour mode
      if(!is24Hour) {
        const char* ampm = (hours < 12) ? "AM" : "PM";
        gfx->setTextColor(YELLOW);
        gfx->setCursor(260, 50);
        gfx->print(ampm);
      }
      
      // Draw 6 sine waves below the clock with different colors
      int waveColors[6] = {RED, GREEN, BLUE, CYAN, YELLOW, 0xF81F}; // 6 different colors
      
      for(int wave = 0; wave < 6; wave++) {
        float waveSpeed = 0.08 + wave * 0.02;
        int waveHeight = 15 + (wave % 3) * 8; // Varying heights
        int waveY = 120 + wave * 20; // Starting below clock, spaced out
        
        for(int x = 0; x < 320; x += 2) {
          int y = waveY + sin((x * 0.02) + (animTime * waveSpeed)) * waveHeight;
          if(y > 100 && y < 240) { // Keep waves in lower area
            gfx->drawPixel(x, y, waveColors[wave]);
          }
        }
      }
      
      break;
    }
    case 16: { // DRUNK - Wobbling time with alcoholic colors
      gfx->fillScreen(BLACK);
      
      // Draw decorative border in drunk/alcohol theme
      gfx->drawRect(10, 10, 300, 220, 0xFD20);    // Amber/whiskey outer border
      gfx->drawRect(12, 12, 296, 216, 0xFC00);    // Orange/beer inner border
      
      // Update drunk offsets with wobble
      for(int i = 0; i < 6; i++) {
        drunkOffset[i][0] = sin(animTime + i * 0.5) * 8;
        drunkOffset[i][1] = cos(animTime * 0.7 + i * 0.3) * 5;
      }
      
      // Draw wobbling digits in alcoholic colors
      char drunkDigits[6];
      sprintf(drunkDigits, "%02d%02d%02d", hours, minutes, seconds);
      
      // Alcoholic color palette - ambers, golds, whiskey colors
      int drunkColors[6] = {0xFD20, 0xFEA0, 0xF800, 0xFC00, 0xFFE0, 0xFD20}; // Amber, gold, red, orange, light yellow
      
      gfx->setFont(&FreeMonoBold18pt7b);
      for(int i = 0; i < 6; i++) {
        int drunkX = 50 + i * 35 + drunkOffset[i][0];
        int drunkY = 120 + drunkOffset[i][1];
        
        gfx->setTextColor(drunkColors[i]); // Each digit gets a drunk color
        gfx->setCursor(drunkX, drunkY);
        gfx->print(drunkDigits[i]);
        
        // Wobbling colons in golden color
        if(i == 1 || i == 3) {
          gfx->setTextColor(0xFFE0); // Golden yellow colons
          gfx->setCursor(drunkX + 25, 120 + drunkOffset[i][1] / 2); // Half wobble for colons
          gfx->print(":");
        }
      }
      break;
    }
  }
}

void drawTimeSettingUI() {
  gfx->fillScreen(0x0010); // Dark blue background
  
  gfx->setFont(&FreeMonoBold18pt7b);
  gfx->setTextColor(YELLOW);
  gfx->setCursor(60, 40);
  gfx->print("SETTINGS");
  
  // Current time display - large and centered
  gfx->setTextColor(WHITE);
  char timeStr[12];
  if(is24Hour) {
    sprintf(timeStr, "%02d:%02d:%02d", hours, minutes, seconds);
  } else {
    int displayHour = hours;
    const char* ampm = (hours < 12) ? "AM" : "PM";
    if(displayHour == 0) displayHour = 12;
    else if(displayHour > 12) displayHour -= 12;
    sprintf(timeStr, "%2d:%02d:%02d %s", displayHour, minutes, seconds, ampm);
  }
  gfx->setCursor(is24Hour ? 80 : 50, 120);
  gfx->print(timeStr);
  
  // PRECISE DIGIT BOUNDARIES - show exactly where to touch each digit
  gfx->setFont();
  gfx->setTextSize(1);
  
  // Draw individual digit touch areas
  gfx->drawRect(78, 88, 25, 35, GREEN);   // H1 (first hour digit)
  gfx->drawRect(103, 88, 25, 35, GREEN);  // H2 (second hour digit) 
  gfx->drawRect(138, 88, 25, 35, CYAN);   // M1 (first minute digit)
  gfx->drawRect(163, 88, 25, 35, CYAN);   // M2 (second minute digit)
  gfx->drawRect(198, 88, 25, 35, MAGENTA); // S1 (first second digit)
  gfx->drawRect(223, 88, 25, 35, MAGENTA); // S2 (second second digit)
  
  // Labels for each digit
  gfx->setTextColor(GREEN);
  gfx->setCursor(82, 80);
  gfx->print("H1");
  gfx->setCursor(107, 80);  
  gfx->print("H2");
  
  gfx->setTextColor(CYAN);
  gfx->setCursor(142, 80);
  gfx->print("M1");
  gfx->setCursor(167, 80);
  gfx->print("M2");
  
  gfx->setTextColor(MAGENTA);
  gfx->setCursor(202, 80);
  gfx->print("S1");
  gfx->setCursor(227, 80);
  gfx->print("S2");
  
  // Demo Mode toggle area
  gfx->drawRect(5, 160, 310, 25, demoMode ? GREEN : RED);
  gfx->setTextColor(demoMode ? GREEN : RED);
  gfx->setCursor(120, 175);
  gfx->print("Demo: ");
  gfx->print(demoMode ? "ON" : "OFF");
  
  // 12/24 Hour format toggle area
  gfx->drawRect(5, 185, 310, 25, is24Hour ? BLUE : ORANGE);
  gfx->setTextColor(is24Hour ? BLUE : ORANGE);
  gfx->setCursor(110, 200);
  gfx->print("Format: ");
  gfx->print(is24Hour ? "24H" : "12H AM/PM");
  
  // Instructions
  gfx->setTextColor(WHITE);
  gfx->setCursor(40, 150);
  gfx->print("Touch each digit to change it");
  
  // Exit area
  gfx->drawRect(5, 210, 310, 25, YELLOW);
  gfx->setTextColor(YELLOW);
  gfx->setCursor(140, 225);
  gfx->print("EXIT");
}

void loop() {
  updateTime();
  handleTouch();
  handleBootButton();
  handleDemoMode();
  
  if(inTimeSet) {
    drawTimeSettingUI();
  } else {
    drawMode();
  }
  
  delay(16); // ~60 FPS
}