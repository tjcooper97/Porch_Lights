#include "helper.h"
  PorchLightSystem sys;
  

void thread_LED();
void thread_System();
void thread_Battery();
void thread_Sensors();
void thread_Time();

#if DEBUGMODE == true
  void print_EEPROM(uint16_t daystoprint);
#endif

  
void setup() {
  wdt_enable(WDTLen);
  sys.thrd[t_battery].init(thread_Battery);
  sys.thrd[t_sensors].init(thread_Sensors);
  sys.thrd[t_time].init(thread_Time);
  sys.thrd[t_system].init(thread_System);
  sys.thrd[t_led].init(thread_LED);

  wdt_reset();
  uint8_t defaultcolors[3][4] = {{0,0,0,255}, {0,0,0,0}, {0,0,0,0}};
  sys.setDefaultColors(defaultcolors);

  if (sys.begin()) {
    wdt_disable();
    #if DEBUGMODE == false
      sys.ledstrip.demo(350);
    #else
      if (sys.foundRTC()) {
        Serial.println(F("Type anything to print a battery history report"));
        uint32_t stime = millis();
        while ((millis() - stime) < 7000) { if (Serial.available()) { print_EEPROM(EEPROMREPORTDAYS); break; }; };
      };
    #endif
    wdt_enable(WDTLen);
  }
  else {
    #if DEBUGMODE == true
      Serial.println(F("Failed system begin, pausing all tasks except battery management"));
    #endif
    for (uint8_t pt = 0; pt < thrd_count; pt++) { if (pt != t_battery) { sys.thrd[pt].setPaused(true); }; }; 
  };

  sys.setThreadPriority(tp_HIGH);
  wdt_reset();
}


void loop() { for (byte i = 0; i < thrd_count; i++) { sys.thrd[i].run(false); }; sys.sleep(SLEEP_8S,8); }
  



  

#if DEBUGMODE == true
  void print_EEPROM(uint16_t daystoprint) {
    daystoprint = daystoprint > 365 ? 365 : daystoprint;
    Serial.println("");
    Serial.println(F("DOY|Morning *F|Morning Volt|Evening *F|Evening Volt|Combined *F|Combined Volt|Charge Volts Gained|Night Volts Used|Heater Usage"));

    uint16_t dayslastyear = isLeapYear(sys.now.getYear()-1) ? 366 : 365;
    uint16_t startdoy = sys.now.getDayOfYear() >= daystoprint ? sys.now.getDayOfYear() - daystoprint : dayslastyear - (daystoprint - sys.now.getDayOfYear()); // 0 based day of year
    uint16_t currdoy = startdoy;
    bool     inpreviousyear = (sys.now.getDayOfYear() < daystoprint);
    uint16_t nextdoy = currdoy+1;
    if (inpreviousyear && (nextdoy >= dayslastyear)) { nextdoy = 0; inpreviousyear = false; }; // from here forward, inpreviousyear relates to nextdoy, NOT currdoy (look at the math at the end of the loop)
    
    uint8_t  ttempm, ttempe;
    double   ttempa;
    double   tvoltm, tvolte, tvolta, tvoltn;
    uint16_t hsecs;

    uint16_t cadr, nadr;
    for (uint16_t printday = 0; printday < daystoprint; printday++) {
      nadr = EPP_DATA_START + (nextdoy * EPP_DATA_SIZE);
      cadr = EPP_DATA_START + (currdoy * EPP_DATA_SIZE);

      hsecs = (EEPROM.read(cadr+EPP_DATA_HEATER) << 8) + EEPROM.read(cadr+EPP_DATA_HEATER+1);

      ttempm = EEPROM.read(cadr+EPP_DATA_MORN_TEMP);
      ttempe = EEPROM.read(cadr+EPP_DATA_EVEN_TEMP);
      ttempa = (double(ttempm)+double(ttempe))/2;

      tvoltm = (double(EEPROM.read(cadr+EPP_DATA_MORN_VOLT))+200)/100;
      tvolte = (double(EEPROM.read(cadr+EPP_DATA_EVEN_VOLT))+200)/100;
      tvolta = (tvoltm+tvolte)/2;
      tvoltn = (double(EEPROM.read(nadr+EPP_DATA_MORN_VOLT))+200)/100;

      Serial.print(currdoy+1);     Serial.print(F("|"));
      Serial.print(ttempm);        Serial.print(F("|")); 
      Serial.print(tvoltm);        Serial.print(F("|"));
      Serial.print(ttempe);        Serial.print(F("|")); 
      Serial.print(tvolte);        Serial.print(F("|"));
      Serial.print(ttempa);        Serial.print(F("|")); 
      Serial.print(tvolta);        Serial.print(F("|"));
      Serial.print(tvolte-tvoltm); Serial.print(F("|")); 
      Serial.print(printday == (daystoprint-1) ? 0.00 : tvolte-tvoltn); Serial.print(F("|"));
      Serial.println(hsecs);

      currdoy = nextdoy; nextdoy++;
      if (inpreviousyear && nextdoy > (dayslastyear-1)) { inpreviousyear = false; nextdoy = 0; };
    };

    Serial.println("");
  }
#endif









void thread_Sensors() { sys.thrd[t_system].setTriggered(true); sys.getNewSensorData(); }
void thread_Time()    { sys.thrd[t_system].setTriggered(true); sys.getNewTimeData(); }




void thread_Battery() {
  sys.thrd[t_system].setTriggered(true);
  sys.getNewBatteryData();

  if (!sys.battery.isChargingAllowed() && sys.battery.isChargingEnabled()) { 
    sys.battery.disableCharging();
    #if DEBUGMODE == true
      sys.serialPrintDateTime();
      if (!sys.battery.isChargingEnabled()) { Serial.println(F("Charging disabled")); } else { Serial.println(F("Attempted & failed to disable charging")); };
    #endif
  };


  while (sys.battery.getTemperature() < TEMP_MAINTAIN && sys.battery.isHeatingAllowed()) {
    if (!sys.battery.isHeating()) { if (!sys.battery.enableHeater()) { break; }; };
    #if DEBUGMODE == true
      sys.serialPrintDateTime();
        Serial.print(F("Heating battery from "));      Serial.print(sys.battery.getTemperature()); 
        Serial.print(F("*F to maintenance temp of ")); Serial.print(TEMP_MAINTAIN); Serial.println("*F");
    #endif
    sys.addHeaterSeconds(sys.sleep(SLEEP_8S,4));
    sys.getNewBatteryData();
  };


  if (sys.battery.isChargingAvailable()) {
    while (sys.battery.getTemperature() < TEMP_MIN_CHARGE && sys.battery.isHeatingAllowed()) {
      if (!sys.battery.isHeating()) { if (!sys.battery.enableHeater()) { break; }; };
      #if DEBUGMODE == true
        sys.serialPrintDateTime();
        Serial.print(F("Heating battery from "));           Serial.print(sys.battery.getTemperature()); 
        Serial.print(F("*F to minimum charging temp of ")); Serial.print(TEMP_MIN_CHARGE); Serial.println("*F");
      #endif
      sys.addHeaterSeconds(sys.sleep(SLEEP_8S,4));
      sys.getNewBatteryData();
    };

    if (!sys.battery.isChargingEnabled() && sys.battery.isChargingAllowed()) { 
      sys.battery.enableCharging();
      #if DEBUGMODE == true
        sys.serialPrintDateTime();
        if (sys.battery.isChargingEnabled()) { Serial.println(F("Charging enabled")); } else { Serial.println(F("Attempted & failed to enable charging")); };
      #endif
    };
  };


  if (sys.battery.isHeating()) { 
    sys.battery.disableHeater();
    #if DEBUGMODE == true
      sys.serialPrintDateTime();
      if (!sys.battery.isHeating()) { Serial.println(F("Heating disabled")); } else { Serial.println(F("Attempted & failed to disable heating")); };
    #endif
    delay(1000); // allow for some voltage recovery (though not 100% obviously, but better than nothing)
    sys.getNewBatteryData();
  };


  if (sys.hasLowBattery()) {
    if (sys.getThreadPriority() != tp_HIGH) {
      #if DEBUGMODE == true
        sys.serialPrintDateTime(); Serial.println(F("Entering battery saver mode"));
      #endif
      if (sys.ledstrip.isLit()) { sys.ledstrip.setBrightness(0,LEDFADEDELAY); };
      sys.setThreadPriority(tp_HIGH);
    };
    sys.sleep(SLEEP_8S,8);
  }
  else if (sys.getThreadPriority() == tp_HIGH) {
    sys.setThreadPriority(tp_MED);
    #if DEBUGMODE == true
      sys.serialPrintDateTime(); Serial.println(F("Exited battery saver mode"));
    #endif
  };
}




bool allowleds = false;
void thread_System() {
  if (sys.foundRTC()) { 
    TimeOfDay tod = sys.now.getTimeOfDay();
    if      (tod == TOD_NIGHT || tod == TOD_MIDNIGHT || tod == TOD_MORNNIGHT) { allowleds = true; }
    else if (tod == TOD_DAWN  || tod == TOD_SUNRISE)                          { allowleds = allowleds && (sys.getAmbientLight() <= DARKTRIGGER); }
    else if (tod == TOD_DUSK  || tod == TOD_SUNSET)                           { allowleds = allowleds || (sys.getAmbientLight() <= DARKTRIGGER); }
    else                                                                      { allowleds = false; };
  }
  else { allowleds = (sys.getAmbientLight() <= DARKTRIGGER); };

  if (sys.battery.getTemperature() < TEMP_MIN_OPERATE || sys.battery.isChargingAvailable() || sys.thrd[t_led].getPaused()) { allowleds = false; };

  if (allowleds) {
    if (sys.getThreadPriority() > tp_LOW) { 
      sys.setThreadPriority(tp_LOW); 
      #if DEBUGMODE == true
        sys.serialPrintDateTime(); Serial.println(F("LEDs enabled"));
      #endif
    };
  }
  else {
    if (sys.ledstrip.isLit()) { sys.ledstrip.setBrightness(0,LEDFADEDELAY); };
    if (sys.getThreadPriority() < tp_MED) { 
      sys.setThreadPriority(tp_MED); 
      #if DEBUGMODE == true
        sys.serialPrintDateTime(); Serial.println(F("LEDs disabled"));
      #endif
    };
  };
  sys.thrd[t_led].setTriggered(allowleds);
}



// These two vars are only for thread_LED()
uint8_t prevholiday   = HOLIDAY_NOTSETUP;
bool    prevlatenight = false;

void thread_LED() {
  double bp =  sys.battery.getPercentage();
  if      (sys.battery.getTemperature() < TEMP_RANGE_LOWER) { bp = bp > 50 ? 50 : bp; }
  else if (sys.battery.getTemperature() < TEMP_RANGE_UPPER) { bp = bp > 75 ? 75 : bp; };

  bool altstairs = (sys.isLateNight() || bp <= 50);

  bool haschanged = ((prevholiday != sys.getCurrentHoliday()) || (prevlatenight != sys.isLateNight()));
  if (haschanged) {
    prevholiday   = sys.getCurrentHoliday();
    prevlatenight = sys.isLateNight();
  };

  uint16_t lsi = 0;
  uint8_t  lss = 0;
  bool     shouldallow = false;
  uint8_t  ledchanges = 0, ledson = 0;
  for (uint8_t pi = 0; pi < LEDSTRIP_UCOUNT; pi++) {
    lsi = sys.ledstrip.getLEDStripIndex(pi);
    lss = sys.ledstrip.getLEDSection(pi);
    shouldallow = false;

    if      (lsi == SP_LEFTF_1  || lsi == SP_LEFTF_3 || lsi == SP_STAIR_7  || lsi == SP_STAIR_10) { shouldallow = true; }
    else if (lsi == SP_STAIR_8  || lsi == SP_STAIR_9)  { shouldallow = !altstairs; }
    else if (lsi == SP_STAIRA_2)                       { shouldallow = altstairs; }
    else if (lsi >= SP_STAIR_5  && lsi <= SP_STAIR_6)  { shouldallow = sys.isLateNight() ? false : bp >= 90; }
    else if (lsi == SP_FRONT_10 || lsi == SP_FRONT_12) { shouldallow = sys.isLateNight() ? false : bp >= 70; }
    else if (lsi == SP_FRONT_6  || lsi == SP_FRONT_8)  { shouldallow = sys.isLateNight() ? false : bp >= 65; }
    else if (lsi == SP_FRONT_2  || lsi == SP_FRONT_4)  { shouldallow = sys.isLateNight() ? false : bp >= 61; }
    else if (lsi == SP_LEFTR_2  || lsi == SP_LEFTR_4)  { shouldallow = sys.isLateNight() ? false : bp >= 57; }
    else if (lsi == SP_RITER_2  || lsi == SP_RITER_4)  { shouldallow = sys.isLateNight() ? false : bp >= 53; }
    else if (lss == SP_LEFTF)                          { shouldallow = sys.isLateNight() ? false : bp >= 50; }
    else if (lss == SP_FRONT3)                         { shouldallow = sys.isLateNight() ? false : bp >= 46; }
    else if (lss == SP_FRONT1)                         { shouldallow = sys.isLateNight() ? false : bp >= 42; }
    else if (lss == SP_LEFTR)                          { shouldallow = sys.isLateNight() ? false : bp >= 38; }
    else if (lss == SP_FRONT2)                         { shouldallow = sys.isLateNight() ? false : bp >= 33; }
    else if (lss == SP_RITER)                          { shouldallow = bp >= 27; }
    else if (lss == SP_STAIR || lsi == SP_STAIRA_1)    { 
      if (bp < 15) { shouldallow = false; }
      else {
        if      (lsi == SP_STAIR_1 || lsi == SP_STAIR_4) { shouldallow = true; }
        else if (lsi == SP_STAIRA_1)                     { shouldallow = altstairs; }
        else                                             { shouldallow = !altstairs; };
      };
    };

    if (sys.ledstrip.getLEDIsAllowed(pi) != shouldallow) { ledchanges++; haschanged = true; sys.ledstrip.setLEDIsAllowed(pi, shouldallow); };
    ledson+=shouldallow;
  };
  
  uint8_t calcdbrightness;
  if (sys.isLateNight() || bp < 30) { calcdbrightness = 20; } 
  else {
                                                 // warm & cold volt - og percent
    if      (bp >= 90) { calcdbrightness = 80; } // 4.00 & 4.03      - 75 & 80
    else if (bp >= 80) { calcdbrightness = 70; } // 3.92 & 3.97      - 65 & 70
    else if (bp >= 70) { calcdbrightness = 60; } // 3.85 & 3.91      - 60 & 65
    else if (bp >= 60) { calcdbrightness = 55; } // 3.77 & 3.86      - 55 & 60
    else if (bp >= 50) { calcdbrightness = 50; } // 3.70 & 3.80      - 50 & 60
    else if (bp >= 40) { calcdbrightness = 40; } // 3.63 & 3.73      - 40 & 50
    else if (bp >= 30) { calcdbrightness = 30; } // 3.56 & 3.66      - 35 & 45
  };

  haschanged = haschanged || (sys.ledstrip.getBrightness() != calcdbrightness);

  if (haschanged) {
    #if DEBUGMODE == true
      sys.serialPrintDateTime();
        Serial.print(F("Updating ("));           Serial.print(String(ledchanges)); 
        Serial.print(F(") LEDs  |  LEDs On: ")); Serial.print(String(ledson)); 
        Serial.print("/");                       Serial.print(String(LEDSTRIP_UCOUNT));
        Serial.print(F("  |  Brightness: "));    Serial.print(String(calcdbrightness));
        Serial.println("%");
    #endif
    if (!sys.ledstrip.setBrightness(calcdbrightness, LEDFADEDELAY)) { 
      sys.thrd[t_led].setPaused(true);
      #if DEBUGMODE == true
        sys.serialPrintDateTime(); Serial.println(F("LED thread paused due to error during update"));
      #endif
    };
  };
}