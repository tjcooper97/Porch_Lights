#ifndef PORCHLIGHTSHELPER_H
#define PORCHLIGHTSHELPER_H
  #include <Arduino.h>
  #include "settings.h"
  #include "led_positions.h"
  #include <EEPROM.h>
    #define EPP_VERIFY_VALUE     0
      #define EPV_VERIFY_VALUE   18
    #define EPP_YEAR             1
    #define EPP_MONTH            2
    #define EPP_DAY              3
    #define EPP_EASTER_YEAR      4
    #define EPP_EASTER_MONTH     5
    #define EPP_EASTER_DAY       6
    #define EPP_DATA_START       500
      #define EPP_DATA_SIZE        6
        #define EPP_DATA_HEATER    0 // u16
        #define EPP_DATA_MORN_TEMP 2 // u8
        #define EPP_DATA_MORN_VOLT 3 // u8
        #define EPP_DATA_EVEN_TEMP 4 // u8
        #define EPP_DATA_EVEN_VOLT 5 // u8
      #define EPP_DATA_MAX_ENTRIES 366
  #include <avr/wdt.h>
    #define  WDTLen WDTO_2S
  #include <LowPower.h>
  #include <Wire.h>
  #include <Adafruit_NeoPixel.h>
  #include <Adafruit_MAX1704X.h>
  #include <NTC_Thermistor.h>
  #include <TDS3231.h>
  #include <TThread.h>
  
  // Threads
    #define t_battery  0
    #define t_sensors  1
    #define t_time     2
      #define t_time_interval_debug   20000
      #define t_time_interval_normal 300000
      #define t_time_interval_quick   10000
    #define t_system   3
    #define t_led      4
    #define thrd_count 5  

  // Holidays
    #define HOLIDAY_NOTSETUP     255
    #define HOLIDAY_NONE         0
    #define HOLIDAY_NEWYEAR      1
    #define HOLIDAY_MLK          2
    #define HOLIDAY_VALENTINE    3
    #define HOLIDAY_PRESIDENTS   4
    #define HOLIDAY_EASTER       5
    #define HOLIDAY_TAXDAY       6
    #define HOLIDAY_EARTHDAY     7
    #define HOLIDAY_MEMORIAL     8
    #define HOLIDAY_BDAY         9
    #define HOLIDAY_JULY4TH      10
    #define HOLIDAY_LABOR        11
    #define HOLIDAY_911          12
    #define HOLIDAY_COLOMBUS     13
    #define HOLIDAY_HALLOWEEN    14
    #define HOLIDAY_USMC         15
    #define HOLIDAY_VETERANS     16
    #define HOLIDAY_THANKSGIVING 17
    #define HOLIDAY_CHRISTMAS    18

  // Input/Output Pins
    #define PIN_OLITE    A0 // Ambient light sensor
    #define PIN_BTEMP1H  A1 // Battery temp sensor 1 5v
    #define PIN_BTEMP1   A2 // Battery temp sensor 1 Input
    #define PIN_BTEMP2H  A3 // Battery temp sensor 2 5v
    #define PIN_BTEMP2   A4 // Battery temp sensor 2 Input
    #define PIN_BHEAT    2  // Battery heater enable pin
    #define PIN_CENABLE  3  // CE (charge enable) on both of the solar chips (allowing for control over charging)
    #define PIN_PGOOD    4  // PGOOD from one of the solar chargers (indicating charge is available)
    #define PIN_LEDSTRIP 6  // Data out pin for the LED strip
  
    



  uint32_t period_t_millis();
  
  
  
  
  struct BatteryStateStruct {
    // Battery info
      double voltage;
      double percentage;

    // Temperature control
      double temperature[2];
      double temprating; // 0 is TEMP_RANGE_LOWER, 1 is TEMP_RANGE_UPPER
      bool   heateron;

    // Charge control
      bool   chargeavailable;
      bool   chargingenabled;

    virtual void reset() {
      voltage    = 0;
      percentage = 0;

      temperature[0] = 0; temperature[1] = 0;
      temprating     = 0;
      heateron       = false;

      chargeavailable = false;
      chargingenabled = false;
    };
  };

  class PBattery {
    private:
      bool _setupcomplete;
      bool _foundmax;

      struct BatteryStateStruct _battery;

    // Dynamic percentage adjustment (adjusted based on battery temperature)
      double _minvolt;
      double _midvolt;
      double _4vpercent;

    public:
      PBattery();
      bool reset();
      bool begin();

      bool foundMax();

      bool getNewData();

      bool isHeatingAllowed();
      bool isHeating();
      bool enableHeater();
      bool disableHeater();

      bool   isChargingAvailable();
      bool   isChargingAllowed();
      bool   isChargingEnabled();
      bool   isCharging();
      bool   enableCharging();
      bool   disableCharging();

      double getVoltage();
      double getMinOpVoltage();
      double getPercentage();
      double getTemperature();
      double getTemperatureRating();

      struct BatteryStateStruct getState();
  };
  






  
  struct PLEDPixelStruct {
    bool     isallowed;
    bool     islit;
    uint16_t stripindex;
    uint8_t  section;
    uint8_t  color[4];
  };

  class PLEDStrip {
    private:
      bool _setupcomplete;
      
      uint8_t _color[3][4];
      uint8_t _colorcount;

      uint8_t _brightness;
      
      struct PLEDPixelStruct pled[LEDSTRIP_UCOUNT];

    public:
      PLEDStrip();
      bool reset();
      bool begin();
      bool demo(uint16_t delayval);

      bool setColor(uint8_t color[3][4]);
          
      bool    isLit();
      uint8_t getBrightness();
      bool    setBrightness(uint8_t brightness);
      bool    setBrightness(uint8_t brightness, uint32_t fadedelay);

      bool     getLEDIsAllowed(uint8_t led);
      bool     setLEDIsAllowed(uint8_t led, bool isallowed);
      bool     getLEDIsLit(uint8_t led);
      uint16_t getLEDStripIndex(uint8_t led);
      uint8_t  getLEDSection(uint8_t led);
  };







  struct SystemBatteryStateStruct : public BatteryStateStruct {
    bool stored;

    SystemBatteryStateStruct& operator=(const BatteryStateStruct& state) {
      BatteryStateStruct::operator=(state);
      return *this;
    }

    void reset() override {
      BatteryStateStruct::reset();
      stored = false;
    };
  };

  class PorchLightSystem {
    private:
    // Current statuses
      bool _setupcomplete;
      bool _lowbattery;
    
    // Colors
      uint8_t  _dcolor[3][4]; // Default
      uint8_t  _hcolor[3][4]; // Holiday

    // Time data
      TTime_Full _now; // This is used just for printing date/time to the serial monitor (this way we aren't changing the public 'now' variable unexpectedly, but still get fresh date/time in the serial monitor)
      bool       _foundrtc;
      uint8_t    _holiday;
      TTime      _easterdate;
      bool       _latenight;
      bool       _recalcHoliday();
      bool       _updateDateInEEPROM();

    // Sensor data
      uint8_t  _ambientlight;

    // Data logging
      uint16_t _heaterseconds;
      struct SystemBatteryStateStruct _morningbattery;
      struct SystemBatteryStateStruct _eveningbattery;
      struct SystemBatteryStateStruct _preveveningbattery;

      inline uint16_t _getEEPROMDataPosition(uint16_t doy);
      bool _storeEEPROMData(uint16_t doy = 0);
      bool _resetEEPROMData(uint16_t doy = 0);


    public:
      PorchLightSystem();
      bool begin();

      bool setDefaultColors(); // defualt user colors
      bool setDefaultColors(uint8_t dcolor[3][4]);

      uint16_t sleep(period_t period);
      uint16_t sleep(period_t period, uint8_t multiplier);

      bool getNewSensorData();
      bool getNewBatteryData();
      bool getNewTimeData();

      uint8_t getAmbientLight();
      bool    hasLowBattery();

      bool addHeaterSeconds(uint16_t secs);

      #if DEBUGMODE == true
        bool serialPrintDateTime();
      #endif

      TThread thrd[thrd_count];

      bool    setThreadPriority(uint8_t threadpriority);
      uint8_t getThreadPriority();

      PBattery  battery;

      PLEDStrip ledstrip;
      bool updateLEDColor();

      TTime_Full now;
      bool    foundRTC() const;
      bool    isLateNight() const;
      uint8_t getCurrentHoliday();
  };
#endif