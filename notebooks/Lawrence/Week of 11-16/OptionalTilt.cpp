#include "OptionalTilt.h"
#include <math.h>
#if USE_ADXL345
#include <Wire.h>
#endif

namespace {
bool tilted=false;
OptionalTilt::Reading latest;
uint32_t lastData=0;
#if USE_ADXL345
uint8_t address=0;
uint32_t lastRead=0, lastRetry=0, tiltStart=0, levelStart=0;
bool readReg(uint8_t reg,uint8_t *dst,uint8_t n) {
  Wire1.beginTransmission(address); Wire1.write(reg);
  if (Wire1.endTransmission(false)!=0) return false;
  if (Wire1.requestFrom(address,n)!=n) {
    while (Wire1.available()) Wire1.read();
    return false;
  }
  for (uint8_t i=0;i<n;++i) dst[i]=Wire1.read();
  return true;
}
bool writeReg(uint8_t reg,uint8_t value) {
  Wire1.beginTransmission(address); Wire1.write(reg); Wire1.write(value);
  return Wire1.endTransmission()==0;
}
bool start() {
  for (uint8_t candidate : {Board::ADXL_ADDR,uint8_t(0x1D)}) {
    address=candidate; uint8_t id=0;
    if (!readReg(0,&id,1) || id!=0xE5) continue;
    // Standby, no old interrupts/FIFO/offsets, 100 Hz, full resolution +/-4 g.
    const uint8_t cfg[][2]={{0x2D,0},{0x2E,0},{0x38,0},{0x1E,0},{0x1F,0},
      {0x20,0},{0x2C,0x0A},{0x31,0x09},{0x2D,0x08}};
    for (const auto &c:cfg) {
      uint8_t check=0;
      if (!writeReg(c[0],c[1]) || !readReg(c[0],&check,1) || check!=c[1]) return false;
    }
    lastData=millis(); latest.present=true; latest.fresh=false;
    Serial.printf("ADXL343/345 OK at 0x%02X; +/-4 g, 100 Hz; dedicated SDA6/SCL7; OLED uses SDA8/SCL9.\n",address);
    return true;
  }
  return false;
}
void lost() {
  latest.present=latest.fresh=false; tilted=false; tiltStart=levelStart=0;
  Serial.println("ADXL343/345 LOST; mass operation continues; retrying every 2 s.");
}
#endif
}

namespace OptionalTilt {
bool active() { return tilted; }
Reading reading() {
  Reading r=latest;
  r.fresh=r.present && millis()-lastData<600;
  return r;
}
void begin() {
#if USE_ADXL345
  Wire1.begin(Board::ACC_SDA, Board::ACC_SCL);
  Wire1.setClock(100000);
  Wire1.setTimeOut(25);
  if (!start()) Serial.println("ADXL343/345 MISSING; check 3V3/GND, CS=3V3, SDO=GND, SDA6/SCL7.");
  lastRetry=millis();
#endif
}
void poll(uint32_t now) {
#if USE_ADXL345
  if (!latest.present) {
    if (now-lastRetry>=2000) { lastRetry=now; start(); }
    return;
  }
  if (now-lastRead<100) return; // Read latest XYZ, not all 100 sensor samples/s.
  lastRead=now;
  uint8_t status=0,b[6];
  if (!readReg(0x30,&status,1)) { lost(); return; }
  if (!(status&0x80)) { if (now-lastData>1000) lost(); return; }
  if (!readReg(0x32,b,6)) { lost(); return; }
  const int16_t x=(int16_t)((uint16_t)b[0]|((uint16_t)b[1]<<8));
  const int16_t y=(int16_t)((uint16_t)b[2]|((uint16_t)b[3]<<8));
  const int16_t z=(int16_t)((uint16_t)b[4]|((uint16_t)b[5]<<8));
  latest.x=x*0.0039f; latest.y=y*0.0039f; latest.z=z*0.0039f;
  latest.magnitude=sqrtf(latest.x*latest.x+latest.y*latest.y+latest.z*latest.z);
  latest.degrees=atan2f(sqrtf(latest.x*latest.x+latest.y*latest.y),fabsf(latest.z))*180/PI;
  latest.fresh=true; lastData=millis();
  // Advisory only: reject angle inference during obvious motion. Sustained
  // acceleration is indistinguishable from gravity with an accelerometer alone.
  if (latest.magnitude<0.8f || latest.magnitude>1.2f) {
    tiltStart=levelStart=0; tilted=false; return;
  }
  if (latest.degrees>=20) {
    levelStart=0;
    if (!tiltStart) tiltStart=now;
    if (now-tiltStart>=2000) tilted=true;
  } else {
    tiltStart=0;
    if (latest.degrees<=5) {
      if (!levelStart) levelStart=now;
      if (now-levelStart>=200) tilted=false;
    } else levelStart=0;
  }
#else
  (void)now;
#endif
}
}
