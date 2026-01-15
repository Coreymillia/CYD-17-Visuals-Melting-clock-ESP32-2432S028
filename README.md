# CYD Melting Clock - 18 Visual Modes

A psychedelic clock for the ESP32-2432S028 (Cheap Yellow Display) with 18 unique visual modes.

## Hardware
- ESP32-2432S028 (CYD) 
- 2.8" TFT Display (320x240)
- Touch screen
- Boot button for time setting
- No RTC (uses internal timer after manual set)

## Controls
- **Touch**: Cycle through visual modes
- **Long Press Boot Button**: Enter time setting mode
- **Demo Mode**: Auto-cycles through all modes every 10 seconds

## Font
- Uses FreeMonoBold18pt7b (Adafruit GFX font)
- Large, readable digits perfect for effects

## 18 Visual Modes

### 1. CLASSIC
- Simple bouncing clock
- Gentle up/down movement
- White text on black background

### 2. MATRIX
- Green digital rain background
- Clock overlaid in center
- Falling character animation

### 3. WAVE
- Clock text follows sine wave motion
- Smooth horizontal wave distortion
- Blue color scheme

### 4. MELTING
- Dripping pixel effects
- Random column melting simulation
- Red/orange color theme

### 5. DIGITAL
- Extreme glitch effects
- Random segment corruption
- RGB color shifts and noise
- Segments flicker and distort

### 6. ANALOG
- Traditional analog clock face
- Hour/minute/second hands
- Classic white on black

### 7. BOUNCING
- Each time component bounces independently
- Hours, minutes, seconds as separate balls
- Physics-based movement with gravity

### 8. FIREWORKS
- Numbers explode into particles
- Random timing (10-30 seconds)
- Colorful particle trails

### 9. SHADOW
- 3D shadow effect
- Black shadow offset behind text
- Creates depth illusion

### 10. NEON
- Multi-layer glow effect
- Bright center with dim outer layers
- Cyberpunk aesthetic

### 11. GHOST
- Translucent screen clearing
- Clock leaves trailing ghosts
- Trippy fade effects

### 12. ORBIT
- Digits rotate around center point
- Colon stays fixed
- Smooth circular motion

### 13. MAGNETIC
- Numbers attract and repel
- Jitter on second changes
- Elastic movement simulation

### 14. RAIN
- Subtle pixel dripping
- Light condensation effect
- Gentle rain-like animation

### 15. BROKEN
- Random segments missing
- Slowly reappear
- Damaged display simulation

### 16. WAVES
- Triple animated sine waves
- Multiple colored wave layers
- Dynamic wave motion below clock

### 17. DRUNK
- Wobbling digits
- Slight rotation effects
- Misaligned positioning
- Smooth intoxicated movement

### 18. PARASITE (CRASHED - REMOVED)
- Was supposed to have tendrils "eating" digits
- Caused device crashes and boot loops
- Removed from final version

## Time Setting
1. Long press BOOT button (GPIO 0)
2. Touch screen areas to adjust:
   - Top left: Hours +
   - Top right: Hours -
   - Middle left: Minutes +
   - Middle right: Minutes -
   - Bottom: Exit and save

## Features
- 12/24 hour format toggle
- Persistent mode selection
- Smooth 60 FPS rendering
- Touch-responsive interface
- Boot button time setting
- Auto-demo mode
- Memory-efficient visual effects

## Technical Details
- Uses Arduino_GFX library for display
- FT6236 for touch input
- EEPROM for settings persistence
- Optimized rendering loops
- Mathematical effects (sin, cos)
- Particle systems
- Color cycling algorithms

## Build Instructions
1. Use PlatformIO
2. Flash to ESP32-2432S028
3. Touch screen to cycle modes
4. Long press boot to set time
5. Enjoy 18 unique visual experiences!

## Notes
- No WiFi required (manual time setting)
- Time resets on power cycle (no RTC)
- Some modes are CPU intensive
- Touch calibration may vary by device
- Best viewed in dim lighting for full effect