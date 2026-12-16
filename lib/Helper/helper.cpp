#include "helper.h"

Adafruit_NeoPixel _strip(LEDSTRIP_COUNT, PIN_LEDSTRIP, NEO_GRBW + NEO_KHZ800);
Adafruit_MAX17048 _max;
Thermistor*       _ntc[2];
TDS3231           _rtc;


uint32_t period_t_millis(period_t period) {
  if      (period == SLEEP_15MS)  { return 15; }
  else if (period == SLEEP_30MS)  { return 30; }
  else if (period == SLEEP_60MS)  { return 60; }
  else if (period == SLEEP_120MS) { return 120; }
  else if (period == SLEEP_250MS) { return 250; }
  else if (period == SLEEP_500MS) { return 500; }
  else if (period == SLEEP_1S)    { return 1000; }
  else if (period == SLEEP_2S)    { return 2000; }
  else if (period == SLEEP_4S)    { return 4000; }
  else if (period == SLEEP_8S)    { return 8000; };
  return 0;
}















PBattery::PBattery() {
  _setupcomplete = false;
  _foundmax = false;

  pinMode(PIN_BHEAT,   OUTPUT); disableHeater();
  pinMode(PIN_CENABLE, OUTPUT); disableCharging();
  pinMode(PIN_BTEMP1H, OUTPUT); digitalWrite(PIN_BTEMP1H, LOW);
  pinMode(PIN_BTEMP1,  INPUT);
  pinMode(PIN_BTEMP2H, OUTPUT); digitalWrite(PIN_BTEMP2H, LOW);
  pinMode(PIN_BTEMP2,  INPUT);
  pinMode(PIN_PGOOD,   INPUT_PULLUP);
  reset(); 
}

bool PBattery::reset() {
  _battery.reset();

  _minvolt   = MIN_OP_VOLT_COLD;
  _midvolt   = 3.7;
  _4vpercent = 90;

  return true;
}

bool PBattery::begin() {
  if (_setupcomplete) { return true; };

  _ntc[0] = new NTC_Thermistor(PIN_BTEMP1,10000,10000,25,3950);
  _ntc[1] = new NTC_Thermistor(PIN_BTEMP2,10000,10000,25,3950);

  _foundmax = _max.begin();

  _setupcomplete = true;
  getNewData();
  return true;
};



bool PBattery::foundMax() { return _foundmax; }



bool PBattery::getNewData() {
  if (!_setupcomplete) { return false; };
  
  _battery.chargeavailable = (digitalRead(PIN_PGOOD) == LOW);

  // Battery temp
    digitalWrite(PIN_BTEMP1H, HIGH); digitalWrite(PIN_BTEMP2H, HIGH); delay(50);
      _ntc[0]->readFahrenheit(); _ntc[1]->readFahrenheit(); // Throw aways  
      double tT = 3; double t0 = 0; double t1 = 0;
      for (uint8_t i = 0; i < tT; i++) {
        t0 += double(_ntc[0]->readFahrenheit());
        t1 += double(_ntc[1]->readFahrenheit());
        delay(5);
      };
    digitalWrite(PIN_BTEMP1H, LOW); digitalWrite(PIN_BTEMP2H, LOW);

    _battery.temperature[0] = (t0/tT)-2; _battery.temperature[1] = (t1/tT)-2;
    double avtemp = (_battery.temperature[0] + _battery.temperature[1]) / 2;
    _battery.temprating = avtemp >= TEMP_RANGE_UPPER ? 1 : avtemp <= TEMP_RANGE_LOWER ? 0 : (avtemp - TEMP_RANGE_LOWER) / (TEMP_RANGE_UPPER - TEMP_RANGE_LOWER);


  // Battery voltage/percentage
    if (!_foundmax) { return true; };

    _max.wake(); 
      delay(50); 
      _battery.voltage = double(_max.cellVoltage());
    _max.hibernate(); 

    _minvolt   = MIN_OP_VOLT_COLD - ((MIN_OP_VOLT_COLD - MIN_OP_VOLT_WARM) * _battery.temprating);
    _midvolt   = 3.8 - (.1 * _battery.temprating);
    _4vpercent = 85 + (5 * _battery.temprating);

    _battery.percentage = _battery.voltage >= 4.1      ? 100 :
                          _battery.voltage <= _minvolt ? 0 :
                          _battery.voltage >  4        ? (_4vpercent + ((100-_4vpercent) * ((_battery.voltage-4) / .1))) :
                          _battery.voltage >= _midvolt ? (50 + ((_4vpercent-50) * ((_battery.voltage-_midvolt) / (4-_midvolt)))) :
                                                         ((_battery.voltage-_minvolt) / (_midvolt-_minvolt)) * 50;

  return true;
};




bool PBattery::isHeatingAllowed() { 
  if (!_setupcomplete) { return false; };
  if (getTemperature() > TEMP_MAX_HEAT) { return false; };
  if (_foundmax && _battery.voltage < (_battery.chargeavailable ? 3.2 : 3.35)) { return false; };
  return true;
}
bool PBattery::isHeating() { return _battery.heateron; }

bool PBattery::enableHeater() {
  if (!_setupcomplete) { return false; };
  if (getTemperature() > TEMP_MAX_HEAT) { disableHeater(); return false; };

  _battery.heateron = true;
  digitalWrite(PIN_BHEAT, HIGH);

  return true;
}

bool PBattery::disableHeater() {
  digitalWrite(PIN_BHEAT, LOW); 
  _battery.heateron = false;
  return true;
}




bool   PBattery::isChargingAvailable() { return !_setupcomplete ? false : _battery.chargeavailable; }
bool   PBattery::isChargingAllowed()   { return (_setupcomplete && (getTemperature() >= TEMP_MIN_CHARGE) && (getTemperature() <= TEMP_MAX_CHARGE)); }
bool   PBattery::isChargingEnabled()   { return !_setupcomplete ? false : _battery.chargingenabled; }
bool   PBattery::isCharging()          { return !_setupcomplete ? false : (_battery.chargingenabled && _battery.chargeavailable); }
bool   PBattery::enableCharging() { 
  if (!isChargingAllowed()) { disableCharging(); return false; };
  _battery.chargingenabled = true;
  digitalWrite(PIN_CENABLE, LOW);
  return true;
}
bool PBattery::disableCharging() {
  digitalWrite(PIN_CENABLE, HIGH);
  _battery.chargingenabled = false;
  return true;
}




double PBattery::getVoltage()           { return (!_foundmax || !_setupcomplete) ? 0                : _battery.voltage; }
double PBattery::getMinOpVoltage()      { return !_setupcomplete                 ? MIN_OP_VOLT_COLD : _minvolt; }
double PBattery::getPercentage()        { return (!_foundmax || !_setupcomplete) ? 0                : _battery.percentage; }
double PBattery::getTemperature()       { return !_setupcomplete                 ? 0                : (_battery.temperature[0] + _battery.temperature[1]) / 2; }
double PBattery::getTemperatureRating() { return !_setupcomplete                 ? 0                : _battery.temprating; }

struct BatteryStateStruct PBattery::getState() { return _battery; }




















































PLEDStrip::PLEDStrip() { 
  _setupcomplete = false;

  uint16_t cp;
  cp=0; pled[cp].stripindex = SP_LEFTF_1; pled[cp].section = SP_LEFTF;
  cp++; pled[cp].stripindex = SP_LEFTF_2; pled[cp].section = SP_LEFTF;
  cp++; pled[cp].stripindex = SP_LEFTF_3; pled[cp].section = SP_LEFTF;
  cp++; pled[cp].stripindex = SP_LEFTF_4; pled[cp].section = SP_LEFTF;
  
  cp++; pled[cp].stripindex = SP_LEFTR_1; pled[cp].section = SP_LEFTR;
  cp++; pled[cp].stripindex = SP_LEFTR_2; pled[cp].section = SP_LEFTR;
  cp++; pled[cp].stripindex = SP_LEFTR_3; pled[cp].section = SP_LEFTR;
  cp++; pled[cp].stripindex = SP_LEFTR_4; pled[cp].section = SP_LEFTR;
  
  cp++; pled[cp].stripindex = SP_FRONT_1;  pled[cp].section = SP_FRONT1;
  cp++; pled[cp].stripindex = SP_FRONT_2;  pled[cp].section = SP_FRONT1;
  cp++; pled[cp].stripindex = SP_FRONT_3;  pled[cp].section = SP_FRONT1;
  cp++; pled[cp].stripindex = SP_FRONT_4;  pled[cp].section = SP_FRONT1;
  cp++; pled[cp].stripindex = SP_FRONT_5;  pled[cp].section = SP_FRONT2;
  cp++; pled[cp].stripindex = SP_FRONT_6;  pled[cp].section = SP_FRONT2;
  cp++; pled[cp].stripindex = SP_FRONT_7;  pled[cp].section = SP_FRONT2;
  cp++; pled[cp].stripindex = SP_FRONT_8;  pled[cp].section = SP_FRONT2;
  cp++; pled[cp].stripindex = SP_FRONT_9;  pled[cp].section = SP_FRONT3;
  cp++; pled[cp].stripindex = SP_FRONT_10; pled[cp].section = SP_FRONT3;
  cp++; pled[cp].stripindex = SP_FRONT_11; pled[cp].section = SP_FRONT3;
  cp++; pled[cp].stripindex = SP_FRONT_12; pled[cp].section = SP_FRONT3;
  
  cp++; pled[cp].stripindex = SP_STAIR_1;  pled[cp].section = SP_STAIR;
  cp++; pled[cp].stripindex = SP_STAIR_2;  pled[cp].section = SP_STAIR;
  cp++; pled[cp].stripindex = SP_STAIR_3;  pled[cp].section = SP_STAIR;
  cp++; pled[cp].stripindex = SP_STAIR_4;  pled[cp].section = SP_STAIR;
  cp++; pled[cp].stripindex = SP_STAIR_5;  pled[cp].section = SP_STAIR;
  cp++; pled[cp].stripindex = SP_STAIR_6;  pled[cp].section = SP_STAIR;
  cp++; pled[cp].stripindex = SP_STAIR_7;  pled[cp].section = SP_STAIR;
  cp++; pled[cp].stripindex = SP_STAIR_8;  pled[cp].section = SP_STAIR;
  cp++; pled[cp].stripindex = SP_STAIR_9;  pled[cp].section = SP_STAIR;
  cp++; pled[cp].stripindex = SP_STAIR_10; pled[cp].section = SP_STAIR;

  cp++; pled[cp].stripindex = SP_STAIRA_1; pled[cp].section = SP_STAIRA;
  cp++; pled[cp].stripindex = SP_STAIRA_2; pled[cp].section = SP_STAIRA;
  
  cp++; pled[cp].stripindex = SP_RITER_1; pled[cp].section = SP_RITER;
  cp++; pled[cp].stripindex = SP_RITER_2; pled[cp].section = SP_RITER;
  cp++; pled[cp].stripindex = SP_RITER_3; pled[cp].section = SP_RITER;
  cp++; pled[cp].stripindex = SP_RITER_4; pled[cp].section = SP_RITER;
  
  reset(); 
}

bool PLEDStrip::reset() {
  uint8_t cv;
  for (uint8_t ci = 0; ci < 3; ci++) { for (cv = 0; cv < 4; cv++) { _color[ci][cv] = 0; }; };
  _color[0][3] = 255;
  _colorcount = 1;

  _brightness = 0;

  for (uint8_t cpled = 0; cpled < LEDSTRIP_UCOUNT; cpled++) { 
    pled[cpled].isallowed = false;
    pled[cpled].islit = false;
    pled[cpled].color[0] = 0; pled[cpled].color[1] = 0; pled[cpled].color[2] = 0;
  };
  if (_setupcomplete) { setBrightness(0,0); };

  return true;
}

bool PLEDStrip::begin() {
  if (!_setupcomplete) { _strip.begin(); _setupcomplete = true; };
  if (_setupcomplete) { _strip.setBrightness(255); setBrightness(0,0); };
  return setBrightness(0,0);
};




bool PLEDStrip::demo(uint16_t delayval) {
  if (!_setupcomplete) { return false; };

  for (uint8_t pi = 0; pi < LEDSTRIP_UCOUNT; pi++) {
    if (pi > 0) { _strip.setPixelColor(pled[pi-1].stripindex, _strip.Color(0,0,0,0)); };
    _strip.setPixelColor(pled[pi].stripindex, _strip.Color(0,0,0,255));
    _strip.show();
    delay(delayval);
  };
  _strip.setPixelColor(pled[(LEDSTRIP_UCOUNT-1)].stripindex, _strip.Color(0,0,0,0));
  _strip.show();

  return true;
}



bool PLEDStrip::setColor(uint8_t color[3][4]) {
  bool somethingchanged = false;

  _colorcount = 0;
  bool foundgreaterthanzero;
  uint8_t pi;
    for (uint8_t ci = 0 ; ci < 3; ci++) {
      foundgreaterthanzero = false;
      for (pi = 0; pi < 4; pi++) { 
        if (_color[ci][pi] != color[ci][pi]) { _color[ci][pi] = color[ci][pi]; somethingchanged = true; };
        foundgreaterthanzero = foundgreaterthanzero || color[ci][pi] > 0;
      };
      if (!foundgreaterthanzero) { break; };
      _colorcount = ci+1;
    };
  if (_colorcount <= 0) { _color[0][3] = 255; _colorcount = 1; somethingchanged = true; };
  
  return somethingchanged;
}


bool    PLEDStrip::isLit()                           { return (_setupcomplete && (_brightness > 0)); }
uint8_t PLEDStrip::getBrightness()                   { return _brightness; }
bool    PLEDStrip::setBrightness(uint8_t brightness) { return setBrightness(brightness,0); }
bool    PLEDStrip::setBrightness(uint8_t brightness, uint32_t fadedelay) {
  if (!_setupcomplete || brightness > 100 || fadedelay > 50) { return false; };
  
  wdt_disable();
  wdt_enable(WDTO_8S);

  uint8_t ci, pi, si; // color, pixel, and special index (used in for loops below)
  uint8_t tcolor[4], fcolor[3][4]; // tcolor (temporary color) is what were setting a pixel to while looping, fcolor (final color) is the final colors for the strip
  for (ci = 0; ci < _colorcount; ci++) { 
    for (pi = 0; pi < 4; pi++) {
      fcolor[ci][pi] = uint8_t(double(_color[ci][pi]) * (double(brightness)/100));
    };
  };
  double fwlevel = uint8_t(255 * (double(brightness)/100)); // final white level for the stairs
  double cperc[2]; // 0:=normal percentage through for loop, 1:=reverse percentage

  for (double cp = (fadedelay == 0 ? 100 : 1); cp < 101; cp++) { // cp is a double to reduce conversions in the loop (this is our working percentage)
    cperc[0] = cp/100;
    cperc[1] = ((100-cp)/100);
    ci = 0;

    for (pi = 0; pi < LEDSTRIP_UCOUNT; pi++) {
      if (!pled[pi].isallowed) {
        if (!pled[pi].islit) { continue; }; // requested off & already off, skip
        // fade down from current color to 0,0,0,0
        for (si = 0; si < 4; si++) { tcolor[si] = uint8_t(double(pled[pi].color[si]) * cperc[1]); };
      }
      else if (pled[pi].section == SP_STAIR || pled[pi].section == SP_STAIRA) { // fading stairs (always white)
        for (si = 0; si < 3; si++) { tcolor[si] = 0; };
        tcolor[3] = uint8_t(double(pled[pi].color[3]) + ((fwlevel - double(pled[pi].color[3])) * cperc[0]));
      }
      else { // fade from current color to fcolor[ci][x]
        for (si = 0; si < 4; si++) { tcolor[si] = uint8_t(double(pled[pi].color[si]) + ((double(fcolor[ci][si]) - double(pled[pi].color[si])) * cperc[0])); };
        ci++;
        if (ci >= _colorcount) { ci = 0; };
      };

      _strip.setPixelColor(pled[pi].stripindex, _strip.Color(tcolor[0], tcolor[1], tcolor[2], tcolor[3]));
      if (cp == 100) { pled[pi].color[0] = tcolor[0]; pled[pi].color[1] = tcolor[1]; pled[pi].color[2] = tcolor[2]; pled[pi].color[3] = tcolor[3]; };
    };

    _strip.show();
    if (fadedelay > 0) { delay(fadedelay); };
  };

  wdt_disable();
  wdt_enable(WDTLen);

  _brightness = brightness;
  bool stripislit = (_brightness > 0);
  for (pi = 0; pi < LEDSTRIP_UCOUNT; pi++) { pled[pi].islit = (pled[pi].isallowed && stripislit); };

  return true;
}




bool     PLEDStrip::getLEDIsAllowed(uint8_t led)                 { if (led >= LEDSTRIP_UCOUNT || !_setupcomplete) { return false; }; return pled[led].isallowed; }
bool     PLEDStrip::setLEDIsAllowed(uint8_t led, bool isallowed) { if (led >= LEDSTRIP_UCOUNT || !_setupcomplete) { return false; }; pled[led].isallowed = isallowed; return true; }
bool     PLEDStrip::getLEDIsLit(uint8_t led)                     { if (led >= LEDSTRIP_UCOUNT || !_setupcomplete) { return false; }; return pled[led].islit; }
uint16_t PLEDStrip::getLEDStripIndex(uint8_t led)                { if (led >= LEDSTRIP_UCOUNT || !_setupcomplete) { return 0; }; return pled[led].stripindex; };
uint8_t  PLEDStrip::getLEDSection(uint8_t led)                   { if (led >= LEDSTRIP_UCOUNT || !_setupcomplete) { return 0; }; return pled[led].section; };























  







PorchLightSystem::PorchLightSystem() {
  _setupcomplete = false;
  
  pinMode(LED_BUILTIN, OUTPUT); digitalWrite(LED_BUILTIN, LOW);
  pinMode(PIN_OLITE, INPUT);

  for (uint8_t cp = A5; cp <= A15; cp++) { pinMode(cp, INPUT_PULLUP); };
  for (uint8_t cp = 22; cp <= 49; cp++) { pinMode(cp, INPUT_PULLUP); };

  _lowbattery = false;

  _foundrtc  = false;
  _holiday   = HOLIDAY_NOTSETUP;
  _latenight = false;

  _ambientlight = 0;

  _heaterseconds = 0;

  _morningbattery.reset();
  _eveningbattery.reset();
  _preveveningbattery.reset();

  now.setRegion(SER_MIDWEST);
  now.setDateFormat(FORMAT_DATE_US);
  now.setTimeFormat(FORMAT_TIME_24);
  now.showCentury(true);
  now.showSeconds(true);
  _now = now;

  setDefaultColors();
}

bool PorchLightSystem::begin() {
  if (_setupcomplete) { return true; };

  wdt_reset();
  #if DEBUGMODE == true
    Serial.begin(115200);
    while (!Serial) { };
    Serial.println(F("Coopers Porch Lights"));
    Serial.print(F("Setting up Threads... ")); 
  #endif
    TThread_Priority = tp_HIGH;
    thrd[t_battery].setPriority(tp_HIGH);
    thrd[t_sensors].setPriority(tp_MED);
    thrd[t_time].setPriority(tp_MED);
    thrd[t_system].setPriority(tp_MED);
    thrd[t_led].setPriority(tp_LOW);

    thrd[t_battery].setTrigType(tt_INTERVAL);
    thrd[t_sensors].setTrigType(tt_INTERVAL);
    thrd[t_time].setTrigType(tt_INTERVAL);
    thrd[t_system].setTrigType(tt_BOOLR);
    thrd[t_led].setTrigType(tt_BOOLR);
    
    thrd[t_battery].setInterval(DEBUGMODE ? 30000 : 600000);
    thrd[t_sensors].setInterval(DEBUGMODE ? 15000 : 60000);
    thrd[t_time].setInterval(DEBUGMODE ? t_time_interval_debug : t_time_interval_normal);
  #if DEBUGMODE == true
    Serial.println(F("Complete!"));
  #endif


  wdt_reset();
  #if DEBUGMODE == true
    Serial.print(F("Setting up LED Strip... "));
    if (ledstrip.begin()) { Serial.println(F("Complete!")); } 
    else                  { Serial.println(F("Error!")); };
  #else
    ledstrip.begin();
  #endif
  

  wdt_reset();
  #if DEBUGMODE == true
    Serial.print(F("Searching for DS3231... "));
  #endif
    if (_rtc.begin()) {
      _foundrtc = true;

      // Uncomment to set time
      // TTime temptime; 
      // temptime.setDate(2026,9,30);
      // temptime.setTime(18,20,30);
      // _rtc.set(temptime);

      now = _rtc.getNow();
      if (now.isDST()) { now.addTime(1,0,0,true); };
      if (now.getYear() < 2026) { 
        _foundrtc = false; 
        #if DEBUGMODE == true
          Serial.println(F("Found but has lost power & the time has not been reset, so considered not found!"));
        #endif
      }
      else {
        #if DEBUGMODE == true 
          Serial.println(F("Found!"));
          Serial.print(F("  >Date:= ")); Serial.print(now.getDayStr() + ", "); Serial.print(now.getMonStr() + " "); Serial.print(now.getDay()); Serial.print(", "); Serial.println(now.getYear());
          Serial.print(F("  >Time:= ")); Serial.println(now.getTime());
        #endif
      };
    }
    else {
      _foundrtc = false;
      #if DEBUGMODE == true
        Serial.println(F("Not Found!"));
      #endif
    };
  

  wdt_reset();
  #if DEBUGMODE == true
    Serial.print(F("Setting up Battery... "));
  #endif
    if (battery.begin()) {
      #if DEBUGMODE == true
        Serial.println(F("Complete!"));
        Serial.print(F("  >Found MAX   := ")); Serial.println(battery.foundMax() ? "True" : "False");
        Serial.print(F("  >Average Temp:= ")); Serial.print(battery.getTemperature()); Serial.println(F("* F"));
        Serial.print(F("  >Voltage     := ")); Serial.print(battery.getVoltage()); Serial.println(F("v"));
        Serial.print(F("  >Percentage  := ")); Serial.print(battery.getPercentage()); Serial.println(F("%"));
        Serial.print(F("  >Charge Avail:= ")); Serial.println(battery.isChargingAvailable() ? "True" : "False");
      #endif
    }
    else {
      #if DEBUGMODE == true
        Serial.println(F("Error!"));
      #endif
    };


  wdt_reset();
  #if DEBUGMODE == true
    Serial.print(F("Verifying EEPROM Integrity... "));
  #endif
    if (EEPROM.read(EPP_VERIFY_VALUE) != EPV_VERIFY_VALUE) {
      #if DEBUGMODE == true
        Serial.println();
        Serial.println(F("  >EEPROM is in an invalid format!"));
        Serial.print(F("  >Reformatting EEPROM... "));
      #endif
        wdt_disable();
        for (uint16_t cep = 1; cep < EEPROM.length(); cep++) { EEPROM.update(cep,0); }; EEPROM.update(EPP_VERIFY_VALUE,EPV_VERIFY_VALUE);
        _updateDateInEEPROM();
        wdt_enable(WDTLen);
      #if DEBUGMODE == true
        Serial.println(F("Complete!"));
      #endif
    }
    else if (_foundrtc) {
      #if DEBUGMODE == true
        Serial.println(F("Complete!"));
        Serial.print(F("  >Loading previous data states from EEPROM... "));
      #endif

      if ((uint16_t(EEPROM.read(EPP_YEAR))+2000) != now.getYear() || EEPROM.read(EPP_MONTH) != now.getMon() || EEPROM.read(EPP_DAY) != now.getDay()) {
        _resetEEPROMData();
        _updateDateInEEPROM();
        #if DEBUGMODE == true
          Serial.println(F("Aborted! (previous running date was not today)"));
        #endif
      }
      else {
        TTime_Full pnow;
        pnow = now;
        pnow.subtractDate(0,0,1);

        uint16_t cepp = _getEEPROMDataPosition(now.getDayOfYear());
        uint16_t pepp = _getEEPROMDataPosition(pnow.getDayOfYear());

        _preveveningbattery.voltage = EEPROM.read(pepp + EPP_DATA_EVEN_VOLT);
        _morningbattery.voltage     = EEPROM.read(cepp + EPP_DATA_MORN_VOLT);
        _eveningbattery.voltage     = EEPROM.read(cepp + EPP_DATA_EVEN_VOLT);

        if (_preveveningbattery.voltage == 0 || (_morningbattery.voltage == 0 && _eveningbattery.voltage != 0)) {
          _preveveningbattery.reset();
          _morningbattery.reset();
          _eveningbattery.reset();
          #if DEBUGMODE == true
            Serial.println(F("Aborted! (not available or bad data)"));
          #endif
        }
        else {
          _heaterseconds = (EEPROM.read(cepp + EPP_DATA_HEATER) << 8) + EEPROM.read(cepp + EPP_DATA_HEATER+1);

          _preveveningbattery.stored = true;
          _preveveningbattery.voltage = (_preveveningbattery.voltage+200)/100;
          _preveveningbattery.temperature[0] = EEPROM.read(pepp + EPP_DATA_EVEN_TEMP);
          _preveveningbattery.temperature[1] = _preveveningbattery.temperature[0];

          if (_morningbattery.voltage > 0) {
            _morningbattery.stored = true;
            _morningbattery.voltage = (_morningbattery.voltage+200)/100;
            _morningbattery.temperature[0] = EEPROM.read(cepp + EPP_DATA_MORN_TEMP);
            _morningbattery.temperature[1] = _morningbattery.temperature[0];

            if (_eveningbattery.voltage > 0) {
              _eveningbattery.stored = true;
              _eveningbattery.voltage = (_eveningbattery.voltage+200)/100;
              _eveningbattery.temperature[0] = EEPROM.read(cepp + EPP_DATA_EVEN_TEMP);
              _eveningbattery.temperature[1] = _eveningbattery.temperature[0];
            };
          };

          #if DEBUGMODE == true
            Serial.println(F("Complete!"));
            Serial.print(F("  >Loading Easter Date from EEPROM... "));
          #endif

          _easterdate.setDate((uint16_t(EEPROM.read(EPP_EASTER_YEAR)) + 2000), EEPROM.read(EPP_EASTER_MONTH), EEPROM.read(EPP_EASTER_DAY));
            
          #if DEBUGMODE == true
            Serial.println(F("Complete!"));
          #endif
        };
      };
    }
    else {
      #if DEBUGMODE == true
        Serial.println(F("Complete!"));
      #endif
    };


  wdt_reset();
  #if DEBUGMODE == true
    serialPrintDateTime(); Serial.println(F("Setup Complete!"));
  #endif
  _setupcomplete = true;
  return true;
}



bool PorchLightSystem::setDefaultColors() { 
  uint8_t defaultcolor[3][4] = {{0,0,0,255}, {0,0,0,0}, {0,0,0,0}};
  return setDefaultColors(defaultcolor);
}
bool PorchLightSystem::setDefaultColors(uint8_t dcolor[3][4]) {
  uint8_t dcy = 0;
  for (uint8_t dcx = 0; dcx < 3; dcx++) { for (dcy = 0; dcy < 4; dcy++) { _dcolor[dcx][dcy] = dcolor[dcx][dcy]; }; };
  return true;
}




uint16_t PorchLightSystem::sleep(period_t period) { return sleep(period,1); }
uint16_t PorchLightSystem::sleep(period_t period, uint8_t multiplier) {
  wdt_reset();

  multiplier = (DEBUGMODE || multiplier < 1 || (_foundrtc && now.getHour() == 23 && now.getMin() > 55)) ? 1 : (multiplier > 8) ? 8 : multiplier;
  uint32_t sleepmillis = period_t_millis(period) * uint32_t(multiplier);

  #if DEBUGMODE == true
    serialPrintDateTime(); 
    Serial.print(F("Sleeping for ")); Serial.print((double(sleepmillis)/1000)); Serial.println(F(" seconds"));
    Serial.flush();
  #endif

  wdt_disable();
    for (uint8_t sl = 0; sl < multiplier; sl++) { LowPower.idle(period, ADC_ON, TIMER5_OFF, TIMER4_OFF, TIMER3_OFF, TIMER2_OFF, TIMER1_OFF, TIMER0_OFF, SPI_OFF, USART3_OFF, USART2_OFF, USART1_OFF, USART0_OFF, TWI_OFF); };
  wdt_enable(WDTLen);

  for (uint8_t ft = 0; ft < thrd_count; ft++) { thrd[ft].setLastRunMillis(thrd[ft].getLastRunMillis() - sleepmillis); };

  wdt_reset();
  return uint16_t(sleepmillis/1000);
}



bool PorchLightSystem::getNewSensorData() {
  _ambientlight = 0;
  uint16_t newal = 0;
  for (uint8_t nalr = 0; nalr < 3; nalr++) { newal += uint16_t(map(analogRead(PIN_OLITE),0,1024,100,0)); };
  newal/=3;
  _ambientlight = newal > 100 ? 100 : uint8_t(newal);
  
  #if DEBUGMODE == true
    serialPrintDateTime();
    Serial.print(F("Sensor  Data  |  Light:= ")); Serial.print(String(_ambientlight) + "%");
    Serial.println();
  #endif

  return true;
}


bool PorchLightSystem::getNewBatteryData() {
  bool gotnewdata = battery.getNewData();
  
  #if DEBUGMODE == true
    serialPrintDateTime();
    Serial.print(F("Battery Data  |  Temp:= ")); Serial.print(battery.getTemperature()); Serial.print("* F");
    Serial.print(F("  |  Volt:= "));    Serial.print(battery.getVoltage());     Serial.print("v"); 
    Serial.print(F("  |  Percent:= ")); Serial.print(battery.getPercentage());  Serial.print("%"); 
    Serial.print(F("  |  CAvail:= "));  Serial.print(battery.isChargingAvailable() ? "True" : "False");
    Serial.print(F("  |  CEnabl:= "));  Serial.println(battery.isCharging() ? "True" : "False");
  #endif

  #if DEBUGMODE == true
    _lowbattery = false;
  #else
    _lowbattery = (!battery.foundMax() || battery.getVoltage() < battery.getMinOpVoltage());
  #endif

  return gotnewdata;
}


bool PorchLightSystem::_recalcHoliday() {
  _holiday = HOLIDAY_NONE;
  if (!_foundrtc) { return false; };

  if (_easterdate.getYear() < now.getYear() || (_easterdate.getYear() == now.getYear() && _easterdate.getDayOfYear() < now.getDayOfYear())) {
    // This calculation is based on the math found here: https://aa.usno.navy.mil/faq/easter
    // Some of these vars easily fit inside 8bit types, but then were doing a bunch of recasting, so might as well use i16 across the board
    int16_t wyear = int16_t((_easterdate.getYear() < now.getYear() && now.getMon() < 5) ? now.getYear() : (now.getYear() + 1));
    int16_t c     = wyear/100;
    int16_t n     = wyear - (19 * (wyear/19));
    int16_t k     = (c-17)/25;
    int16_t i     = c - (c/4) - ((c-k) / 3) + (n*19) + 15;
            i     = i - (30 * (i/30));
            i     = i - (i/28) * (1 - (i/28) * (29 / (i+1)) * ((21-n) / 11));
    int16_t j     = wyear + (wyear/4) + i + 2 - c + (c/4);
            j     = j - (7 * (j/7));
    int16_t l     = i-j;
    uint8_t wmon  = uint8_t(3 + ((l+40) / 44));
    uint8_t wday  = uint8_t(l + 28 - (31 * (wmon/4)));

    _easterdate.setDate(wyear, wmon, wday);

    EEPROM.update(EPP_EASTER_YEAR,  uint8_t(_easterdate.getYear() - 2000));
    EEPROM.update(EPP_EASTER_MONTH, _easterdate.getMon());
    EEPROM.update(EPP_EASTER_DAY,   _easterdate.getDay());
  };

  if (now.getMon() == JANUARY) {
    if      (now.getDay() == 1) { _holiday = HOLIDAY_NEWYEAR; }
    else if (now.getDay() > 14 && now.getDay() < 22 && now.getDayOfWeek() == MONDAY) { _holiday = HOLIDAY_MLK; };
    return true;
  };
  if (now.getMon() == FEBRUARY) {
    if      (now.getDay() == 14) { _holiday = HOLIDAY_VALENTINE; }
    else if (now.getDay() > 14 && now.getDay() < 22 && now.getDayOfWeek() == MONDAY) { _holiday = HOLIDAY_PRESIDENTS; };
    return true;
  };
  if (_easterdate.getYear() == now.getYear() && _easterdate.getDayOfYear() == now.getDayOfYear()) {
    _holiday = HOLIDAY_EASTER;
    return true;
  };
  if (now.getMon() == APRIL) { 
    if      (now.getDay() == 15) { _holiday = HOLIDAY_TAXDAY; }
    else if (now.getDay() == 22) { _holiday = HOLIDAY_EARTHDAY; };
    return true;
  };
  if (now.getMon() == MAY)       { if (now.getDay() >  24 && now.getDayOfWeek() == MONDAY) { _holiday = HOLIDAY_MEMORIAL; }; return true; };
  if (now.getMon() == JUNE)      { if (now.getDay() == 22)                                 { _holiday = HOLIDAY_BDAY; };     return true; };
  if (now.getMon() == JULY)      { if (now.getDay() == 4)                                  { _holiday = HOLIDAY_JULY4TH; };  return true; };
  if (now.getMon() == SEPTEMBER) { 
    if      (now.getDay() < 8 && now.getDayOfWeek() == MONDAY) { _holiday = HOLIDAY_LABOR; }
    else if (now.getDay() == 11)                               { _holiday = HOLIDAY_911; };
    return true;
  };
  if (now.getMon() == OCTOBER) { 
    if      (now.getDay() > 7 && now.getDay() < 15 && now.getDayOfWeek() == MONDAY) { _holiday = HOLIDAY_COLOMBUS; }
    else if (now.getDay() == 31) { _holiday = HOLIDAY_HALLOWEEN; };
    return true;
  };
  if (now.getMon() == NOVEMBER)  { 
    if      (now.getDay() == 10) { _holiday = HOLIDAY_USMC; }
    else if (now.getDay() == 11) { _holiday = HOLIDAY_VETERANS; }
    else if (now.getDay() > 20 && now.getDay() < 30) {
      if ((now.getDayOfWeek() == WEDNESDAY && now.getDay() < 28)
       || (now.getDayOfWeek() == THURSDAY  && now.getDay() > 21 && now.getDay() < 29)
       || (now.getDayOfWeek() == FRIDAY    && now.getDay() > 22)) 
      { _holiday = HOLIDAY_THANKSGIVING; };
    };
    return true;
  };
  if (now.getMon() == DECEMBER) {
    if (now.getDay() == 24 || now.getDay() == 25) { _holiday = HOLIDAY_CHRISTMAS; return true; };
    if (now.getDay() == 31)                       { _holiday = HOLIDAY_NEWYEAR; };
  };
  
  return true;
}


bool PorchLightSystem::getNewTimeData() {
  _latenight = !battery.isChargingAvailable() && (battery.getTemperature() < TEMP_RANGE_UPPER || battery.getPercentage() <= 60);

  if (!_foundrtc) { return false; };
  _now = now;
  now = _rtc.getNow();
  if (now.isDST()) { now.addTime(1,0,0,true); };

  // If the battery is below a set level & we didn't get a certain amount of charge today, then we wanna have an extended latenight mode
    // We don't do this based on .stored because it gets reset to false at midnight, meaning we'd not have a full extended latenight mode
    // The whole point of this check is for the initial bootup edge case, where we may have missed morning/evening states due to bootup timing
  if (!_latenight && (now.getTimeOfDay() == TOD_NIGHT || now.getTimeOfDay() == TOD_MIDNIGHT || now.getTimeOfDay() == TOD_MORNNIGHT) && 
      _morningbattery.voltage > 0 && _eveningbattery.voltage > 0 && battery.getPercentage() < 80) {

    if ((_eveningbattery.voltage - _morningbattery.voltage) < (_preveveningbattery.voltage == 0 ? .06 : _preveveningbattery.voltage - _morningbattery.voltage)) { 
      _latenight = true; 
    };
  };

  // This speeds up the time thread when near midnight so holiday lighting changes happens more accurately
  if (now.getHour() == 23 && now.getMin() > 50) { thrd[t_time].setInterval(t_time_interval_quick); };

  if      (_latenight)        { _latenight = (now.getHour() >= 23 || now.getHour() <= 3); } // max latenight mode time window
  else if (now.getHour() < 3) { _latenight = true; }; // standard latenight mode if no other triggers

  if (now.getTimeOfDay() != _now.getTimeOfDay() || !thrd[t_sensors].getPaused()) { thrd[t_sensors].setPaused((!DEBUGMODE && now.getTimeOfDay() != TOD_DAWN && now.getTimeOfDay() != TOD_SUNRISE && now.getTimeOfDay() != TOD_SUNSET && now.getTimeOfDay() != TOD_DUSK)); };


  bool shouldupdateleds = false;

  if (_holiday == HOLIDAY_NOTSETUP) { _recalcHoliday(); shouldupdateleds = true; };

  if (now.getDay() != _now.getDay()) { 
    thrd[t_time].setInterval(DEBUGMODE ? t_time_interval_debug : t_time_interval_normal); // reset interval here to avoid dst weirdness
    _recalcHoliday();
    _storeEEPROMData(_now.getDayOfYear());
    _resetEEPROMData();
    _updateDateInEEPROM();
    shouldupdateleds = true;
  }
  else if ((!_morningbattery.stored && now.getTimeOfDay() == TOD_MORNING   && now.getSunriseMinutes()+30 < now.getTotalMinutes()) ||
           (!_eveningbattery.stored && now.getTimeOfDay() == TOD_AFTERNOON && now.getSunsetMinutes()-40  < now.getTotalMinutes())) {
    _storeEEPROMData();
  };

  if (shouldupdateleds) { updateLEDColor(); };

  #if DEBUGMODE == true
    serialPrintDateTime();
    Serial.print(F("Time    Data  |  TimeOfDay:= ")); Serial.print(now.getTimeOfDayStr());
    Serial.print(F("  |  Current Holiday:= ")); Serial.print(_holiday);
    
    uint8_t srh = uint8_t(double(now.getSunriseMinutes()) / 60);
    uint8_t srm = now.getSunriseMinutes()-(srh*60);
    uint8_t ssh = uint8_t(double(now.getSunsetMinutes()) / 60);
    uint8_t ssm = now.getSunsetMinutes()-(ssh*60);
    Serial.print(F("  |  Sunrise:= ")); Serial.print(srh); Serial.print(":"); Serial.print(srm < 10 ? "0" : ""); Serial.print(srm);
    Serial.print(F("  |  Sunset:= "));  Serial.print(ssh); Serial.print(":"); Serial.print(ssm < 10 ? "0" : ""); Serial.println(ssm);
  #endif

  return true;
}



uint16_t PorchLightSystem::_getEEPROMDataPosition(uint16_t doy) { doy--; return EPP_DATA_START + (doy*EPP_DATA_SIZE); }


bool PorchLightSystem::_storeEEPROMData(uint16_t doy) {
  if (doy == 0) { if (!_foundrtc) { return false; } else { doy = now.getDayOfYear(); }; };
  uint16_t cepp = _getEEPROMDataPosition(doy);
  if (cepp < EPP_DATA_START) { return false; };

  EEPROM.update(cepp + EPP_DATA_HEATER,   uint8_t(_heaterseconds >> 8));
  EEPROM.update(cepp + EPP_DATA_HEATER+1, uint8_t(_heaterseconds & 0xFF));

  if (!_morningbattery.stored && now.getTimeOfDay() == TOD_MORNING && now.getSunriseMinutes()+30 < now.getTotalMinutes()) {
    _morningbattery = battery.getState();
    EEPROM.update(cepp + EPP_DATA_MORN_TEMP, uint8_t((_morningbattery.temperature[0] + _morningbattery.temperature[1])/2));
    EEPROM.update(cepp + EPP_DATA_MORN_VOLT, uint8_t((_morningbattery.voltage*100)-200));    
    _morningbattery.stored = true;
  }
  else if (!_eveningbattery.stored && now.getTimeOfDay() == TOD_AFTERNOON && now.getSunsetMinutes()-40 < now.getTotalMinutes()) {
    _preveveningbattery = _eveningbattery;
    _eveningbattery = battery.getState();
    EEPROM.update(cepp + EPP_DATA_EVEN_TEMP, uint8_t((_eveningbattery.temperature[0] + _eveningbattery.temperature[1])/2));
    EEPROM.update(cepp + EPP_DATA_EVEN_VOLT, uint8_t((_eveningbattery.voltage*100)-200));    
    _eveningbattery.stored = true;
  };

  return true;
}

bool PorchLightSystem::_resetEEPROMData(uint16_t doy) {
  _heaterseconds = 0;
  _morningbattery.stored = false;
  _eveningbattery.stored = false;

  if (doy == 0) { if (!_foundrtc) { return false; } else { doy = now.getDayOfYear(); }; };
  uint16_t cepp = _getEEPROMDataPosition(doy);
  if (cepp < EPP_DATA_START) { return false; };
  for (uint16_t offset = 0; offset < EPP_DATA_SIZE; offset++) { EEPROM.update(cepp+offset, 0); };

  return true;
}

bool PorchLightSystem::_updateDateInEEPROM() {
  if (!_foundrtc) { return false; }
  EEPROM.update(EPP_YEAR,  uint8_t(now.getYear()-2000));
  EEPROM.update(EPP_MONTH, now.getMon());
  EEPROM.update(EPP_DAY,   now.getDay());
  return true;
}


uint8_t PorchLightSystem::getAmbientLight() { return _setupcomplete ? _ambientlight : 0; }
bool    PorchLightSystem::hasLowBattery()   { return _lowbattery; }

bool PorchLightSystem::addHeaterSeconds(uint16_t secs) { _heaterseconds+=secs; return true; }


#if DEBUGMODE == true
  bool PorchLightSystem::serialPrintDateTime() {
    if (!_foundrtc) { return false; };
    _now = _rtc.getNow();
    if (_now.isDST()) { _now.addTime(1,0,0,true); };
    Serial.print(_now.getDate() + " - " + _now.getTime() + "  |  ");
    return true;
  }
#endif


bool PorchLightSystem::setThreadPriority(uint8_t threadpriority) { 
  #if DEBUGMODE == true
    serialPrintDateTime(); Serial.print(F("Changed thread priority to:= ")); Serial.println(threadpriority);
  #endif
  TThread_Priority = threadpriority;
  return true;
}
uint8_t PorchLightSystem::getThreadPriority() { return TThread_Priority; }


bool PorchLightSystem::updateLEDColor() { 
  if (getCurrentHoliday() == HOLIDAY_NONE) { return ledstrip.setColor(_dcolor); };

  uint8_t pi; for (uint8_t ci = 0 ; ci < 3; ci++) { for (pi = 0; pi < 4; pi++) { _hcolor[ci][pi] = 0; }; };
    
  if      (_holiday == HOLIDAY_NEWYEAR)      { _hcolor[0][2] = 255;                                           _hcolor[1][0] = 222; _hcolor[1][1] = 193; _hcolor[1][2] = 4; }
  else if (_holiday == HOLIDAY_MLK)          { _hcolor[0][0] = 146; _hcolor[0][1] = 3;   _hcolor[0][2] = 255; _hcolor[1][0] = 222; _hcolor[1][1] = 193; _hcolor[1][2] = 4; }
  else if (_holiday == HOLIDAY_VALENTINE)    { _hcolor[0][0] = 255;                                           _hcolor[1][3] = 255; }
  else if (_holiday == HOLIDAY_TAXDAY)       { _hcolor[0][1] = 255; }
  else if (_holiday == HOLIDAY_EASTER)       { _hcolor[0][2] = 255;                                           _hcolor[1][0] = 222; _hcolor[1][1] = 193; _hcolor[1][2] = 4; }
  else if (_holiday == HOLIDAY_EARTHDAY)     { _hcolor[0][2] = 255;                                           _hcolor[1][1] = 255; }
  else if (_holiday == HOLIDAY_BDAY)         { _hcolor[0][0] = 146; _hcolor[0][1] = 3;   _hcolor[0][2] = 255; }
  else if (_holiday == HOLIDAY_PRESIDENTS
        || _holiday == HOLIDAY_MEMORIAL
        || _holiday == HOLIDAY_JULY4TH
        || _holiday == HOLIDAY_LABOR
        || _holiday == HOLIDAY_911
        || _holiday == HOLIDAY_COLOMBUS
        || _holiday == HOLIDAY_VETERANS)     { _hcolor[0][0] = 255;                                           _hcolor[1][3] = 255;                                         _hcolor[2][2] = 255; }
  else if (_holiday == HOLIDAY_HALLOWEEN)    { _hcolor[0][0] = 146; _hcolor[0][1] = 3;   _hcolor[0][2] = 255; _hcolor[1][0] = 247; _hcolor[1][1] = 125; _hcolor[1][2] = 2; }
  else if (_holiday == HOLIDAY_USMC)         { _hcolor[0][0] = 255;                                           _hcolor[1][0] = 222; _hcolor[1][1] = 193; _hcolor[1][2] = 4; }
  else if (_holiday == HOLIDAY_THANKSGIVING) { _hcolor[0][0] = 247; _hcolor[0][1] = 125; _hcolor[0][2] = 2; }
  else if (_holiday == HOLIDAY_CHRISTMAS)    { _hcolor[0][0] = 255;                                           _hcolor[1][1] = 255; }
  else                                       { _hcolor[0][3] = 255; };

  return ledstrip.setColor(_hcolor); 
}


bool    PorchLightSystem::foundRTC() const    { return _foundrtc; }
bool    PorchLightSystem::isLateNight() const { return _latenight; }
uint8_t PorchLightSystem::getCurrentHoliday() { 
  if (!_setupcomplete) { return HOLIDAY_NONE; };
  if (_holiday == HOLIDAY_NOTSETUP) { _recalcHoliday(); };
  return _holiday;
}