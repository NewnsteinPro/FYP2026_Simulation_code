#include <Arduino.h>

#include <Wire.h>

#include <LiquidCrystal_I2C.h>

#include <DHTesp.h>



// ============================================================

// RSTX-SMS

// Remote Satellite Transmission Site Management System

// Wokwi Simulation

// ============================================================



// ---------------- PIN DEFINITIONS ----------------



#define DHT_PIN 16



#define TRIG_PIN 18

#define ECHO_PIN 19



#define LCD_SDA 21

#define LCD_SCL 22



#define MAINS_PIN 34

#define GENERATOR_PIN 35



#define RADIO_RSSI_PIN 32  // Single potentiometer representing radio signal strength





#define MAINS_LED 12

#define GENERATOR_LED 13

#define ALARM_LED 23



#define BUZZER_PIN 2





// ---------------- SYSTEM SETTINGS ----------------



#define RADIO1_FREQ 95.5



#define RSSI_ON_AIR_LIMIT 40.0



#define LOW_FUEL_WARNING 20.0

#define LOW_FUEL_CRITICAL 10.0



#define HIGH_TEMP 40.0

#define HIGH_HUMIDITY 80.0



#define TANK_HEIGHT 100.0



#define POWER_THRESHOLD 0.30



#define MAINS_FAILURE_DELAY 10000UL

#define GENERATOR_OVERRUN 30000UL



#define SENSOR_INTERVAL 3000UL

#define RADIO_INTERVAL 5000UL

#define LCD_INTERVAL 4000UL

#define STATUS_INTERVAL 10000UL





// ---------------- OBJECTS ----------------



LiquidCrystal_I2C lcd(0x27, 20, 4);



DHTesp dht;





// ---------------- SENSOR VARIABLES ----------------



float temperature = 0.0;

float humidity = 0.0;



float fuelLevel = 0.0;



float mainsCurrent = 0.0;

float generatorCurrent = 0.0;



float radio1RSSI = 0.0;





// ---------------- STATUS VARIABLES ----------------



bool radio1OnAir = false;



bool mainsAvailable = false;

bool generatorRunning = false;



bool alarmActive = false;





// ---------------- ALERT FLAGS ----------------



bool lowFuelWarningSent = false;

bool lowFuelCriticalSent = false;



bool highTempSent = false;

bool highHumiditySent = false;



bool noPowerSent = false;



bool radio1FailureSent = false;



bool generatorOverrunSent = false;





// ---------------- POWER TIMERS ----------------



bool mainsFailureTiming = false;



unsigned long mainsFailureStart = 0;



unsigned long generatorStartTime = 0;





// ---------------- GENERAL TIMERS ----------------



unsigned long lastSensorRead = 0;

unsigned long lastRadioCheck = 0;

unsigned long lastLCDUpdate = 0;

unsigned long lastStatusPrint = 0;





// ---------------- LCD ----------------



int lcdPage = 0;





// SIMULATED GSM FUNCTIONS

// ============================================================



void sendSMS(const String &message)

{

  Serial.println();

  Serial.println("======================================");

  Serial.println("             SIM800L SMS");

  Serial.println("======================================");

  Serial.println("TO: +265990364242");

  Serial.println("MESSAGE: " + message);

  Serial.println("======================================");

  Serial.println();

}





void makeCall()

{

  Serial.println();

  Serial.println("======================================");

  Serial.println("            SIM800L CALL");

  Serial.println("======================================");

  Serial.println("CALLING: +265990364242");

  Serial.println("======================================");

  Serial.println();

}





// ============================================================

// ALARM SYSTEM

// ============================================================



void updateAlarmOutput()

{

  if (alarmActive)

  {

    digitalWrite(ALARM_LED, HIGH);

    digitalWrite(BUZZER_PIN, HIGH);

  }

  else

  {

    digitalWrite(ALARM_LED, LOW);

    digitalWrite(BUZZER_PIN, LOW);

  }

}





void alarm(const String &message)

{

  alarmActive = true;



  updateAlarmOutput();



  Serial.println();

  Serial.println("!!! SYSTEM ALARM !!!");

  Serial.println(message);

  Serial.println();



  sendSMS("RSTX-SMS ALERT: " + message);

}





bool allConditionsNormal()

{

  bool fuelNormal =

    fuelLevel > LOW_FUEL_CRITICAL;



  bool temperatureNormal =

    temperature < HIGH_TEMP;



  bool humidityNormal =

    humidity < HIGH_HUMIDITY;



  bool powerNormal =

    mainsAvailable || generatorRunning;



  bool radioNormal = radio1OnAir;



  return fuelNormal &&

         temperatureNormal &&

         humidityNormal &&

         powerNormal &&

         radioNormal;

}





void clearAlarmIfNormal()

{

  if (allConditionsNormal())

  {

    alarmActive = false;



    updateAlarmOutput();

  }

}





// ============================================================

// DHT22

// ============================================================



void readEnvironment()

{

  TempAndHumidity data =

    dht.getTempAndHumidity();





  if (isnan(data.temperature) ||

      isnan(data.humidity))

  {

    Serial.println("DHT22 read failed.");



    return;

  }





  temperature = data.temperature;

  humidity = data.humidity;





  // HIGH TEMPERATURE



  if (temperature >= HIGH_TEMP)

  {

    if (!highTempSent)

    {

      alarm(

        "High temperature: " +

        String(temperature, 1) +

        " C"

      );



      highTempSent = true;

    }

  }

  else

  {

    highTempSent = false;

  }





  // HIGH HUMIDITY



  if (humidity >= HIGH_HUMIDITY)

  {

    if (!highHumiditySent)

    {

      alarm(

        "High humidity: " +

        String(humidity, 1) +

        " %"

      );



      highHumiditySent = true;

    }

  }

  else

  {

    highHumiditySent = false;

  }

}





// ============================================================

// HC-SR04 FUEL SENSOR

// ============================================================



float getDistance()

{

  digitalWrite(TRIG_PIN, LOW);



  delayMicroseconds(2);



  digitalWrite(TRIG_PIN, HIGH);



  delayMicroseconds(10);



  digitalWrite(TRIG_PIN, LOW);





  unsigned long duration =

    pulseIn(

      ECHO_PIN,

      HIGH,

      30000UL

    );





  if (duration == 0)

  {

    return TANK_HEIGHT;

  }





  float distance =

    duration * 0.0343 / 2.0;





  return distance;

}





void readFuel()

{

  float distance =

    getDistance();





  if (distance < 0)

  {

    distance = 0;

  }





  if (distance > TANK_HEIGHT)

  {

    distance = TANK_HEIGHT;

  }





  fuelLevel =

    ((TANK_HEIGHT - distance) /

     TANK_HEIGHT) * 100.0;





  // CRITICAL FUEL



  if (fuelLevel <= LOW_FUEL_CRITICAL)

  {

    if (!lowFuelCriticalSent)

    {

      alarm(

        "CRITICAL LOW FUEL: " +

        String(fuelLevel, 1) +

        " %"

      );



      makeCall();



      lowFuelCriticalSent = true;



      lowFuelWarningSent = true;

    }

  }





  // LOW FUEL



  else if (fuelLevel <= LOW_FUEL_WARNING)

  {

    if (!lowFuelWarningSent)

    {

      alarm(

        "Low fuel: " +

        String(fuelLevel, 1) +

        " %"

      );



      lowFuelWarningSent = true;

    }



    lowFuelCriticalSent = false;

  }





  // NORMAL FUEL



  else

  {

    lowFuelWarningSent = false;



    lowFuelCriticalSent = false;

  }

}





// ============================================================

// ANALOG SIMULATION

// ============================================================



float readCurrent(int pin)

{

  int raw =

    analogRead(pin);





  float current =

    (raw / 4095.0) * 1.0;





  return current;

}





float readRSSI()
{
  int raw = analogRead(RADIO_RSSI_PIN);





  float rssi =

    (raw / 4095.0) * 100.0;





  return rssi;

}





// ============================================================

// POWER MONITORING

// ============================================================



void readPower()

{

  mainsCurrent =

    readCurrent(MAINS_PIN);





  generatorCurrent =

    readCurrent(GENERATOR_PIN);





  bool previousMains =

    mainsAvailable;





  bool previousGenerator =

    generatorRunning;





  mainsAvailable =

    mainsCurrent >= POWER_THRESHOLD;





  generatorRunning =

    generatorCurrent >= POWER_THRESHOLD;





  // MAINS LED



  digitalWrite(

    MAINS_LED,

    mainsAvailable ? HIGH : LOW

  );





  // GENERATOR LED



  digitalWrite(

    GENERATOR_LED,

    generatorRunning ? HIGH : LOW

  );





  // MAINS AVAILABLE



  if (mainsAvailable)

  {

    mainsFailureTiming = false;



    mainsFailureStart = 0;





    if (!previousMains &&

        previousGenerator)

    {

      Serial.println(

        "ESCOM mains restored."

      );





      generatorStartTime = 0;



      generatorOverrunSent = false;

    }

  }





  // MAINS FAILURE



  else

  {

    if (!mainsFailureTiming)

    {

      mainsFailureTiming = true;



      mainsFailureStart =

        millis();





      Serial.println(

        "ESCOM mains failure detected."

      );



      Serial.println(

        "Starting failure timer..."

      );

    }

  }





  // GENERATOR STARTED



  if (generatorRunning &&

      !previousGenerator)

  {

    generatorStartTime =

      millis();



    generatorOverrunSent =

      false;





    Serial.println(

      "Generator started."

    );

  }





  // GENERATOR OFF



  if (!generatorRunning)

  {

    generatorStartTime = 0;



    generatorOverrunSent = false;

  }





  // GENERATOR OVERRUN



  if (generatorRunning &&

      generatorStartTime > 0)

  {

    unsigned long runtime =

      millis() -

      generatorStartTime;





    if (runtime >= GENERATOR_OVERRUN &&

        !generatorOverrunSent)

    {

      alarm(

        "Generator running beyond expected 30 seconds."

      );



      generatorOverrunSent = true;

    }

  }





  // NO POWER



  if (!mainsAvailable &&

      !generatorRunning)

  {

    if (

      mainsFailureTiming &&

      millis() - mainsFailureStart >=

      MAINS_FAILURE_DELAY

    )

    {

      if (!noPowerSent)

      {

        alarm(

          "CRITICAL: NO MAINS AND NO GENERATOR POWER."

        );





        makeCall();





        noPowerSent = true;

      }

    }

  }

  else

  {

    noPowerSent = false;

  }

}





// ============================================================

// RADIO 1 MONITORING ONLY
// ============================================================

void checkRadio1()
{
  radio1RSSI = readRSSI();
  radio1OnAir = (radio1RSSI >= RSSI_ON_AIR_LIMIT);

  if (!radio1OnAir)
  {
    if (!radio1FailureSent)
    {
      alarm("Radio 1 signal failure at " + String(RADIO1_FREQ, 1) + " MHz");
      radio1FailureSent = true;
    }
  }
  else
  {
    if (radio1FailureSent)
      Serial.println("Radio 1 signal restored.");
    radio1FailureSent = false;
  }
}

void monitorRadio()
{
  checkRadio1();
}


// LCD HELPER

// ============================================================



void clearLCDLine(byte row)

{

  lcd.setCursor(

    0,

    row

  );





  lcd.print(

    "                    "

  );

}





// ============================================================

// LCD RADIO PAGE

// ============================================================



void displayRadioPage()
{
  for (byte r = 0; r < 4; r++) clearLCDLine(r);

  lcd.setCursor(0, 0);
  lcd.print("MBC RADIO 1 STATUS");
  lcd.setCursor(0, 1);
  lcd.print("Freq: ");
  lcd.print(RADIO1_FREQ, 1);
  lcd.print(" MHz");
  lcd.setCursor(0, 2);
  lcd.print("RSSI: ");
  lcd.print(radio1RSSI, 1);
  lcd.print("%");
  lcd.setCursor(0, 3);
  lcd.print("Status: ");
  lcd.print(radio1OnAir ? "ON AIR" : "SIGNAL FAIL");
}


// LCD ENVIRONMENT PAGE

// ============================================================



void displayEnvironmentPage()

{

  for (

    byte r = 0;

    r < 4;

    r++

  )

  {

    clearLCDLine(r);

  }





  lcd.setCursor(0, 0);



  lcd.print(

    "ENVIRONMENT"

  );





  lcd.setCursor(0, 1);



  lcd.print(

    "Temp: "

  );



  lcd.print(

    temperature,

    1

  );



  lcd.print(

    (char)223

  );



  lcd.print("C");





  lcd.setCursor(0, 2);



  lcd.print(

    "Humidity: "

  );



  lcd.print(

    humidity,

    1

  );



  lcd.print("%");





  lcd.setCursor(0, 3);



  lcd.print(

    "Fuel: "

  );



  lcd.print(

    fuelLevel,

    1

  );



  lcd.print("%");

}





// ============================================================

// LCD POWER PAGE

// ============================================================



void displayPowerPage()

{

  for (

    byte r = 0;

    r < 4;

    r++

  )

  {

    clearLCDLine(r);

  }





  lcd.setCursor(0, 0);



  lcd.print(

    "POWER STATUS"

  );





  lcd.setCursor(0, 1);



  lcd.print(

    "Mains: "

  );



  lcd.print(

    mainsAvailable ?

    "ESCOM" :

    "OFF"

  );



  lcd.print(" ");



  lcd.print(

    mainsCurrent,

    2

  );



  lcd.print("A");





  lcd.setCursor(0, 2);



  lcd.print(

    "Generator: "

  );



  lcd.print(

    generatorRunning ?

    "ON" :

    "OFF"

  );





  lcd.setCursor(0, 3);



  lcd.print(

    "Gen I: "

  );



  lcd.print(

    generatorCurrent,

    2

  );



  lcd.print("A");

}





// ============================================================

// LCD ALERT PAGE

// ============================================================



void displayAlertPage()

{

  for (

    byte r = 0;

    r < 4;

    r++

  )

  {

    clearLCDLine(r);

  }





  lcd.setCursor(0, 0);



  lcd.print(

    "SYSTEM ALERT"

  );





  lcd.setCursor(0, 1);





  if (alarmActive)

  {

    lcd.print(

      "!!! ALARM ACTIVE !!!"

    );

  }

  else

  {

    lcd.print(

      "System Normal"

    );

  }





  lcd.setCursor(0, 2);



  lcd.print("Fuel ");



  lcd.print(

    fuelLevel,

    0

  );



  lcd.print("% T:");



  lcd.print(

    temperature,

    0

  );



  lcd.print("C");





  lcd.setCursor(0, 3);



  lcd.print("P:");



  lcd.print(

    (

      mainsAvailable ||

      generatorRunning

    ) ?

    "OK" :

    "FAIL"

  );





  lcd.print(" R:");





  lcd.print(

    (

      radio1OnAir

    ) ?

    "OK" :

    "FAIL"

  );

}





// ============================================================

// UPDATE LCD

// ============================================================



void updateLCD()

{

  switch (lcdPage)

  {

    case 0:



      displayRadioPage();



      break;





    case 1:



      displayEnvironmentPage();



      break;





    case 2:



      displayPowerPage();



      break;





    case 3:



      displayAlertPage();



      break;





    default:



      lcdPage = 0;



      displayRadioPage();



      break;

  }





  lcdPage++;





  if (lcdPage > 3)

  {

    lcdPage = 0;

  }

}





// ============================================================

// SERIAL STATUS

// ============================================================



void printStatus()

{

  Serial.println();



  Serial.println(

    "========== RSTX-SMS STATUS =========="

  );





  Serial.print(

    "Temperature: "

  );



  Serial.print(

    temperature,

    1

  );



  Serial.println(" C");





  Serial.print(

    "Humidity: "

  );



  Serial.print(

    humidity,

    1

  );



  Serial.println(" %");





  Serial.print(

    "Fuel: "

  );



  Serial.print(

    fuelLevel,

    1

  );



  Serial.println(" %");





  Serial.print(

    "Mains current: "

  );



  Serial.print(

    mainsCurrent,

    2

  );



  Serial.print(" A -> ");





  Serial.println(

    mainsAvailable ?

    "ESCOM" :

    "OFF"

  );





  Serial.print(

    "Generator current: "

  );



  Serial.print(

    generatorCurrent,

    2

  );



  Serial.print(" A -> ");





  Serial.println(

    generatorRunning ?

    "RUNNING" :

    "OFF"

  );





  Serial.print(

    "Radio 1 RSSI: "

  );



  Serial.print(

    radio1RSSI,

    1

  );



  Serial.print(" % -> ");





  Serial.println(

    radio1OnAir ?

    "ON AIR" :

    "SIGNAL FAIL"

  );





  Serial.print(

    "Alarm: "

  );





  Serial.println(

    alarmActive ?

    "ACTIVE" :

    "NORMAL"

  );





  Serial.println(

    "======================================"

  );

}





// ============================================================

// SETUP

// ============================================================



void setup()

{

  Serial.begin(115200);
  pinMode(RADIO_RSSI_PIN, INPUT);





  // HC-SR04



  pinMode(

    TRIG_PIN,

    OUTPUT

  );



  pinMode(

    ECHO_PIN,

    INPUT

  );





  // OUTPUTS



  pinMode(

    MAINS_LED,

    OUTPUT

  );



  pinMode(

    GENERATOR_LED,

    OUTPUT

  );



  pinMode(

    ALARM_LED,

    OUTPUT

  );



  pinMode(

    BUZZER_PIN,

    OUTPUT

  );





  // INITIAL OUTPUTS



  digitalWrite(

    MAINS_LED,

    LOW

  );



  digitalWrite(

    GENERATOR_LED,

    LOW

  );



  digitalWrite(

    ALARM_LED,

    LOW

  );



  digitalWrite(

    BUZZER_PIN,

    LOW

  );





  // DHT22



  dht.setup(

    DHT_PIN,

    DHTesp::DHT22

  );





  // I2C LCD



  Wire.begin(

    LCD_SDA,

    LCD_SCL

  );





  lcd.init();



  lcd.backlight();





  // STARTUP SCREEN



  lcd.clear();





  lcd.setCursor(

    0,

    0

  );



  lcd.print(

    "RSTX-SMS"

  );





  lcd.setCursor(

    0,

    1

  );



  lcd.print(

    "Remote Site Mgmt"

  );





  lcd.setCursor(

    0,

    2

  );



  lcd.print(

    "Wokwi Simulation"

  );





  lcd.setCursor(

    0,

    3

  );



  lcd.print(

    "Starting..."

  );





  delay(2000);





  lcd.clear();





  // SERIAL STARTUP



  Serial.println();



  Serial.println(

    "======================================"

  );



  Serial.println(

    "          RSTX-SMS STARTED"

  );



  Serial.println(

    " Remote Satellite Transmission"

  );



  Serial.println(

    "      Site Management System"

  );



  Serial.println(

    "======================================"

  );





  // INITIAL SENSOR READINGS



  readEnvironment();



  readFuel();



  readPower();



  checkRadio1();





  updateLCD();

}





// ============================================================

// MAIN LOOP

// ============================================================



void loop()
{
  unsigned long now = millis();
  // READ SENSOR
  if (now - lastSensorRead >= SENSOR_INTERVAL
  )
  { lastSensorRead =  now;
    readEnvironment();
    readFuel();
    readPower();
    clearAlarmIfNormal();
  }
  // CHECK RADIO
  if (now - lastRadioCheck >= RADIO_INTERVAL
  )
  {lastRadioCheck = now;
    monitorRadio();
    clearAlarmIfNormal();
  }
  // UPDATE LCD
  if (now - lastLCDUpdate >= LCD_INTERVAL
  )
  {  lastLCDUpdate = now;
    updateLCD();
  }
    // SERIAL MONITOR
  if (now - lastStatusPrint >= STATUS_INTERVAL
  )
  {
    lastStatusPrint =
      now;
    printStatus();
  }
  delay(5);
}