#define BLYNK_TEMPLATE_ID "TMPL31ID_t874"
#define BLYNK_AUTH_TOKEN "rHqyDiBWbt6FjHJdtS8sTF2T1R_wkY0G"
#define BLYNK_TEMPLATE_NAME "IoT Based smart energy meter"

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <PZEM004Tv30.h>
#include <HardwareSerial.h>
#include <Preferences.h>
#include <LiquidCrystal_I2C.h>
#include <Wire.h>
#include "time.h"

// ================= LCD =================
LiquidCrystal_I2C lcd(0x27,16,2);

// ================= WIFI =================
const char* ssidList[] = {"Airtel_akhi_8514","Circuit_diagram","WIFI3"};
const char* passList[] = {"Air@15336","circuit2814","PASS3"};
int wifiCount = 3;

// ================= HARDWARE =================
HardwareSerial pzemSerial(2);
PZEM004Tv30 pzem(pzemSerial,16,17);
Preferences pref;

// ================= RESET =================
#define RESET_BUTTON 0

// ================= COST =================
#define COST_PER_UNIT 6.0
float cost = 0;

// ================= CALIBRATION =================
float powerCalibration = 1.225;

// ================= VARIABLES =================
float voltage=0,current=0,power=0,energy=0;
float lastEnergy=0;

float dailyEnergy=0, weeklyEnergy=0, monthlyEnergy=0;

int lastDay=-1,lastWeek=-1,lastMonth=-1;

bool wifiConnected=false;

unsigned long lastWiFiTry=0;
unsigned long lastSensor=0;
unsigned long lastLCD=0;

int screen=0;

// ================= DEFAULT TIME =================
void setDefaultTime()
{
  struct tm t;
  t.tm_year = 2026-1900;
  t.tm_mon  = 2;
  t.tm_mday = 18;
  t.tm_hour = 12;
  t.tm_min  = 1;
  t.tm_sec  = 0;

  time_t tt = mktime(&t);
  struct timeval now = { tt, 0 };
  settimeofday(&now, NULL);
}

// ================= WIFI =================
void handleWiFi()
{
  if(WiFi.status()==WL_CONNECTED){
    if(!wifiConnected){
      configTime(19800,0,"pool.ntp.org");
    }
    wifiConnected=true;
    return;
  }

  wifiConnected=false;

  if(millis()-lastWiFiTry < 5000) return;
  lastWiFiTry = millis();

  static int i=0;
  WiFi.begin(ssidList[i], passList[i]);
  i++;
  if(i>=wifiCount) i=0;
}

// ================= RESET =================
void fullReset()
{
  dailyEnergy=0;
  weeklyEnergy=0;
  monthlyEnergy=0;
  lastEnergy=energy;

  pref.clear();
}

void checkResetButton()
{
  if(digitalRead(RESET_BUTTON)==LOW)
  {
    fullReset();
    delay(800);
  }
}

BLYNK_WRITE(V8)
{
  if(param.asInt()==1)
  {
    fullReset();
  }
}

// ================= ENERGY =================
void readEnergy()
{
  float v=pzem.voltage();
  float c=pzem.current();
  float p=pzem.power();
  float e=pzem.energy();

  voltage=isnan(v)?0:v;
  current=isnan(c)?0:c;
  power=isnan(p)?0:(p*powerCalibration);
  energy=isnan(e)?energy:e;

  if(voltage<1){ voltage=0; current=0; power=0; }
  if(current<0.05) current=0;
  if(power<5) power=0;

  float delta = energy-lastEnergy;
  if(delta<0 || delta>5) delta=0;

  lastEnergy=energy;

  dailyEnergy+=delta;
  weeklyEnergy+=delta;
  monthlyEnergy+=delta;

  struct tm t;
  if(getLocalTime(&t))
  {
    if(t.tm_mday!=lastDay){
      dailyEnergy=0;
      lastDay=t.tm_mday;
    }

    if(t.tm_wday==0 && t.tm_wday!=lastWeek){
      weeklyEnergy=0;
      lastWeek=t.tm_wday;
    }

    if(t.tm_mon!=lastMonth){
      monthlyEnergy=0;
      lastMonth=t.tm_mon;
    }
  }

  cost = energy*COST_PER_UNIT;

  pref.putFloat("daily",dailyEnergy);
  pref.putFloat("weekly",weeklyEnergy);
  pref.putFloat("monthly",monthlyEnergy);
  pref.putFloat("lastE",lastEnergy);

  if(wifiConnected)
  {
    Blynk.virtualWrite(V0,voltage);
    Blynk.virtualWrite(V1,current);
    Blynk.virtualWrite(V2,energy);
    Blynk.virtualWrite(V9,power);

    Blynk.virtualWrite(V5,dailyEnergy);
    Blynk.virtualWrite(V6,weeklyEnergy);
    Blynk.virtualWrite(V7,monthlyEnergy);

    Blynk.virtualWrite(V3,cost);
  }
}

// ================= LCD =================
void clearLine(int line)
{
  lcd.setCursor(0,line);
  lcd.print("                ");
}

void updateLCD()
{
  if(millis()-lastLCD < 800) return; // 🔥 faster
  lastLCD = millis();

  struct tm t;
  getLocalTime(&t);

  clearLine(0);
  clearLine(1);

  switch(screen)
  {
    case 0:
      lcd.setCursor(0,0);
      lcd.printf("%02d/%02d %02d:%02d:%02d",
      t.tm_mday,t.tm_mon+1,t.tm_hour,t.tm_min,t.tm_sec);

      lcd.setCursor(0,1);
      lcd.print("Energy Meter");
    break;

    case 1:
      lcd.setCursor(0,0);
      lcd.print("Volt:");
      lcd.print(voltage,1);

      lcd.setCursor(0,1);
      lcd.print("Curr:");
      lcd.print(current,2);
    break;

    case 2:
      lcd.setCursor(0,0);
      lcd.print("Power:");
      lcd.print(power,0);

      lcd.setCursor(0,1);
      lcd.print("Energy:");
      lcd.print(energy,3);
    break;

    case 3:
      lcd.setCursor(0,0);
      lcd.print("Cost Rs:");
      lcd.print(cost,1);

      lcd.setCursor(0,1);
      lcd.print("Units:");
      lcd.print(energy,2);
    break;
  }

  screen++;
  if(screen>3) screen=0;
}

// ================= SETUP =================
void setup()
{
  Serial.begin(115200);

  delay(1500);

  Wire.begin(21,22);

  lcd.init();
  lcd.backlight();

  lcd.setCursor(0,0);
  lcd.print("BOOTING...");
  delay(1000);

  pinMode(RESET_BUTTON,INPUT_PULLUP);

  pref.begin("energy",false);

  dailyEnergy=pref.getFloat("daily",0);
  weeklyEnergy=pref.getFloat("weekly",0);
  monthlyEnergy=pref.getFloat("monthly",0);
  lastEnergy=pref.getFloat("lastE",0);

  pzemSerial.begin(9600,SERIAL_8N1,16,17);

  setDefaultTime();   // 🔥 default time

  WiFi.begin(ssidList[0], passList[0]);
  Blynk.config(BLYNK_AUTH_TOKEN);
}

// ================= LOOP =================
void loop()
{
  handleWiFi();

  if(wifiConnected){
    Blynk.run();
  }

  if(millis()-lastSensor > 2000){
    lastSensor = millis();
    readEnergy();
  }

  updateLCD();
  checkResetButton();
}