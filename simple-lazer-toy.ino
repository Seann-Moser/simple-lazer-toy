#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>
#include <CodeCell.h>

// --- Pins & Constants ---
#define LASER_PIN 2
#define BUTTON_PIN 22
// 15 minutes = 15 * 60 * 1000 milliseconds
#define AUTO_STOP_INTERVAL 900000UL 

enum MoveType { STRAIGHT, WAVE, ZIGZAG, SPIRAL, RANDOM_JITTER };

CodeCell myCodeCell;
Adafruit_PWMServoDriver pca = Adafruit_PWMServoDriver(0x40);
bool isSystemOff = false;
struct DualBevelConfig {
    uint8_t chLeft = 0, chRight = 1;
    int leftCenterUs = 1500, rightCenterUs = 1500;
    int leftMinUs = 500, leftMaxUs = 2500;
    int rightMinUs = 500, rightMaxUs = 2500;
    int leftDir = 1, rightDir = 1;
    int maxDeltaUs = 900;
    float smoothing = 0.05f; 
};

DualBevelConfig mixCfg;
unsigned long intervals[] = {14400000UL, 21600000UL, 28800000UL, 43200000UL, 0};
int intervalIndex = 0; // Starts at 4 Hours
unsigned long PLAY_DURATION = 900000UL; 

unsigned long cycleStartMillis = 0;
bool isCycleActive = true;
// State & Timer Variables
float curSpin = 0, curTilt = 0;
float targetSpin = 0, targetTilt = 0;
float startSpin = 0, startTilt = 0;
float pathProgress = 1.0f;
float pathSpeed = 0.01f;
MoveType currentPattern = STRAIGHT;

bool isMoving = false;
bool servosAttached = false;
unsigned long lastActiveMillis = 0; // Tracks when movement started

// --- Core Helper Functions ---

static float applySmoothing(float current, float target, float alpha) {
    return current + alpha * (target - current);
}

static uint16_t usToTicks(int us) {
    return (uint16_t)((us * 4096L) / 20000L);
}

void detachServos() {
    if (servosAttached) {
        pca.setPWM(mixCfg.chLeft, 0, 0);
        pca.setPWM(mixCfg.chRight, 0, 0);
        servosAttached = false;
        Serial.println("Auto-Sleep: Servos Detached.");
    }
}

void writeToServos(float s, float t) {
    servosAttached = true;
    float leftCmd = (s + t);
    float rightCmd = (s - t);
    int leftUs = mixCfg.leftCenterUs + (mixCfg.leftDir * (int)(leftCmd * mixCfg.maxDeltaUs));
    int rightUs = mixCfg.rightCenterUs + (mixCfg.rightDir * (int)(rightCmd * mixCfg.maxDeltaUs));
    pca.setPWM(mixCfg.chLeft, 0, usToTicks(constrain(leftUs, mixCfg.leftMinUs, mixCfg.leftMaxUs)));
    pca.setPWM(mixCfg.chRight, 0, usToTicks(constrain(rightUs, mixCfg.rightMinUs, mixCfg.rightMaxUs)));
}

void pickNewTarget() {
    startSpin = targetSpin;
    startTilt = targetTilt;
    targetSpin = (random(-1000, 1000) / 1000.0f); 
    targetTilt = (random(-700, 100) / 1000.0f);
    currentPattern = (MoveType)random(0, 5);
    pathProgress = 0;
    pathSpeed = random(5, 25) / 1000.0f;
}

// --- Arduino Lifecycle ---

void setup() {
    Serial.begin(115200);
    pinMode(LASER_PIN, OUTPUT);
    pinMode(BUTTON_PIN, INPUT_PULLUP);
    myCodeCell.Init(MOTION_TAP_DETECTOR);
    pca.begin();
    pca.setPWMFreq(50);
    
    randomSeed(analogRead(0)); // Seed randomness
    pickNewTarget();
}

void setModeLED(int index) {
    if (isSystemOff) {
        myCodeCell.LED(0, 0, 0); // LED Off
        return;
    }
    switch(index) {
        case 0: myCodeCell.LED(0, 0, 0xFF); break;   // Blue (4h)
        case 1: myCodeCell.LED(0xFF, 0, 0xFF); break; // Purple (6h)
        case 2: myCodeCell.LED(0xFF, 0xFF, 0); break; // Yellow (8h)
        case 3: myCodeCell.LED(0xFF, 0xFF, 0xFF); break; // White (12h)
    }
}

void loop() {
    int rate = 50;
    if (myCodeCell.Run(rate)) {
        unsigned long currentMillis = millis();
        
        // 1. Check for Tap to Toggle
// 1. Interaction: Tap to cycle modes (4h -> 6h -> 8h -> 12h -> OFF -> 4h)
        if (myCodeCell.Motion_TapDetectorRead()) {
            intervalIndex++;
            if (intervalIndex > 4) {
                intervalIndex = 0; // Back to 4h
                isSystemOff = false;
            } else if (intervalIndex == 4) {
                isSystemOff = true;
            }

            // Visual Feedback
            if (isSystemOff) {
                myCodeCell.LED(0xFF, 0, 0); // Flash Red for OFF
                delay(300);
                myCodeCell.LED(0, 0, 0);
            } else {
                setModeLED(intervalIndex); // Show selected mode color
                delay(300);
            }
            
            cycleStartMillis = currentMillis; 
            if (isSystemOff) isMoving = false;
            else isMoving = true; // Start a play session immediately when a timed mode is picked
        }

        // 2. Interval & Power Management
        if (!isSystemOff) {
            unsigned long elapsed = currentMillis - cycleStartMillis;
            
            if (elapsed < PLAY_DURATION) {
                isMoving = true;
            } else if (elapsed < intervals[intervalIndex]) {
                // We are in the "Wait" period of the cycle
                isMoving = false;
                myCodeCell.LED(0, 0, 0); // Keep LED off during the long wait
            } else {
                // Interval reached! Reset cycle to start playing again
                cycleStartMillis = currentMillis;
                isMoving = true;
            }
        }

        // 3. Laser & Movement Execution
        if (isMoving && !isSystemOff) {
            digitalWrite(LASER_PIN, HIGH);
            
            // Handle autonomous pathing
            if (pathProgress < 1.0f) {
                pathProgress += pathSpeed;
                float baseS = startSpin + (targetSpin - startSpin) * pathProgress;
                float baseT = startTilt + (targetTilt - startTilt) * pathProgress;
                
                // Pattern variations
                float finalS = baseS;
                float finalT = baseT;
                if(currentPattern == WAVE) finalT += 0.15f * sin(pathProgress * PI * 4.0f);
                if(currentPattern == ZIGZAG) finalS += 0.10f * (sin(pathProgress * PI * 10.0f) > 0 ? 0.05f : -0.05f);
                if(currentPattern == SPIRAL) {
                    float r = 0.2f * (1.0f - pathProgress);
                    finalS += r * cos(pathProgress * PI * 6.0f);
                    finalT += r * sin(pathProgress * PI * 6.0f);
                }

                curSpin = applySmoothing(curSpin, finalS, mixCfg.smoothing);
                curTilt = applySmoothing(curTilt, finalT, mixCfg.smoothing);
                writeToServos(curSpin, curTilt);
            } else {
                static int pause = 0;
                if (pause++ > rate) { pickNewTarget(); pause = 0; }
            }

            // Keep the mode color on dimly so you know which timer is running
            setModeLED(intervalIndex);

        } else {
            // Stopped or OFF
            digitalWrite(LASER_PIN, LOW);
            
            // Smoothly return to center before detaching
            curSpin = applySmoothing(curSpin, 0, 0.05f);
            curTilt = applySmoothing(curTilt, 0, 0.05f);
            
            if (fabsf(curSpin) < 0.01f && fabsf(curTilt) < 0.01f) {
                detachServos();
            } else {
                writeToServos(curSpin, curTilt);
         
            }
        }
    }
}