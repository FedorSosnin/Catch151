#pragma once
// The Knomi hardware as the sketch sees it (same interface as knomi_hal.h), without hardware.
// The host is built with BOARD_HOST and BOARD_KNOMI_V2: it is a Knomi with something else underneath.
#include <Arduino.h>
#include "Arduino_GFX_Library.h"
#include "pin_config.h"

// Host internals (host_runtime.cpp): the state set by the hostXxx() functions of host.h
void hostPanelSetBrightness(uint8_t v);
void hostCanvasFlushed();
bool hostPointerRead(int16_t *x, int16_t *y);
float hostTiltValue();
bool hostTiltIsSensor();  // it's a real tilt sensor's (a phone in the browser), not the arrow keys'
bool hostArrowDir(int8_t *dx, int8_t *dy);  // the arrow held (the last one pressed): a step's direction
int hostTypedKey();  // the next key typed on a keyboard (host.h hostTypeKey()), or -1
#define HOST_KEY_BACKSPACE 8
#define HOST_KEY_ENTER 13
#define HOST_KEY_ESCAPE 27
void pressOverlay();  // the sketch's press preview, drawn over every frame

class KnomiPanel {
public:
  KnomiPanel(Arduino_DataBus *, int, int, bool, int, int) {}
  void setBrightness(uint8_t v) { hostPanelSetBrightness(v); }
};

// The XL's three frames (src/ws21_hal.h), for the host test only (hostXl(true)): with direct drawing on (render():
// ws21DirectForScreen()), the game draws straight into one of three frames handed out in turn. On the XL that frame
// still holds the picture from three flushes back; here it's filled with HOST_XL_POISON, a colour nothing draws, so a
// screen that flushes without painting all of itself shows it, and each frame flushed is checked for it inside the
// round screen (gHostXlBad, gHostXlFirstBad: where, from gHostXlWhere). The Games menu's light drawn alone into such a
// frame was one (2.2.19 to 2.2.22: the XL flipped between the menu and old screens). Off, as the Mac, Windows and the
// web always are, setDirect() and reshow() change nothing and the canvas is as ever.
#define HOST_XL_POISON 0x781F
inline bool gWs21DirectOk = true;  // (the XL's console DIRECT switch; on the computers only the test's XL frames read it)
extern uint32_t gHostXlFrames, gHostXlBad;  // frames flushed drawn straight, and those with poison showing
extern const char *gHostXlWhere;           // what the test is showing (its label goes with the first bad frame)
extern char gHostXlFirstBad[128];

class ScaledCanvas : public Arduino_Canvas {
public:
  explicit ScaledCanvas(KnomiPanel *) : Arduino_Canvas(LCD_WIDTH, LCD_HEIGHT) {}
  ~ScaledCanvas() override { hostXl(false); }
  void flush(bool = false) override {
    pressOverlay();
    if (xl_) xlPresent();
    hostCanvasFlushed();
  }
  // as the XL's (ws21_hal.h): direct drawing on or off; the picture last shown again (after a turn); the XL's frames on
  void setDirect(bool on);
  bool isDirect() const { return direct_; }
  void reshow() {
    if (!(xl_ && direct_)) flush();  // (drawing straight, the frame last shown stays on show)
  }
  void hostXl(bool on);
  // what the screen shows: the canvas, or with the XL's frames the one last flushed
  const uint16_t *shown() { return xl_ && last_ ? last_ : framebuffer(); }
  // for the console's SHOT command: what the Knomi's panel would show
  uint16_t *panelBuffer();
private:
  void xlPresent();
  void xlHandOut();
  uint16_t *panel_ = nullptr;
  bool xl_ = false, direct_ = false;
  uint16_t *canvas_ = nullptr, *frm_[3] = {}, *last_ = nullptr;
};

class KnomiTouch {
public:
  void setPins(int, int) {}
  template <class W> bool begin(W &, uint8_t, int, int) { return true; }
  void reset() {}
  void setMaxCoordinates(int, int) {}
  void setMirrorXY(bool, bool) {}

  // simulated touch from the serial console, in logical coordinates
  void inject(int16_t x, int16_t y, uint32_t ms) { swipe(x, y, x, y, ms); }
  void swipe(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint32_t ms) {
    ix = x0; iy = y0; jx = x1; jy = y1; iMs = ms ? ms : 1; iUntil = millis() + iMs; iOn = true;
  }

  uint8_t getPoint(int16_t *x, int16_t *y, uint8_t) {
    if (iOn) {
      int32_t left = (int32_t)(iUntil - millis());
      if (left > 0) {
        *x = jx - (jx - ix) * left / (int32_t)iMs;
        *y = jy - (jy - iy) * left / (int32_t)iMs;
        return 1;
      }
      iOn = false;
      return 0;
    }
    return hostPointerRead(x, y) ? 1 : 0;
  }

private:
  int16_t ix = 0, iy = 0, jx = 0, jy = 0;
  uint32_t iUntil = 0, iMs = 1;
  bool iOn = false;
};

// The arrow keys act as the accelerometer: -1..1 is the 30 degrees at which the game reaches its limit
class KnomiAccel {
public:
  template <class W> bool begin(W &) { return true; }
  bool ready() const { return true; }
  bool read(float g[3]) {
    g[0] = g[1] = g[2] = 0;
    g[KNOMI_TILT_AXIS] = hostTiltValue() * 0.5f / KNOMI_TILT_SIGN;
    return true;
  }
};
