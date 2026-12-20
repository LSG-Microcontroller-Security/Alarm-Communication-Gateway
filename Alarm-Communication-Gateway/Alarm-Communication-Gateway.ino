/* Know Your SRAM

This little sketch prints on the serial monitor
the boundaries of .data and .bss memory areas,
of the Heap and the Stack and the amount of
free memory.

Main code from Leonardo Miliani:
www.leonardomiliani.com

freeRam() agorithm from JeeLabs:
http://jeelabs.org/2011/05/22/atmega-memory-use/

This code is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public
License as published by the Free Software Foundation; either
version 3.0 of the License, or (at your option) any later version.

This code is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

Reviewed on 26/03/2013

*/

//for some MCUs (i.e. the ATmega2560) there's no definition for RAMSTART
#ifndef RAMSTART
extern int __data_start;
#endif

extern int __data_end;
//extern int __bss_start;
//extern int __bss_end;
extern int __heap_start;
extern int __brkval;
#include <OneWire.h>
#include <Wire.h>
#include <LiquidCrystal_SR3W.h>
#include <LiquidCrystal_SR2W.h>
#include <LiquidCrystal_SR.h>
#include <LiquidCrystal_I2C.h>
#include <LiquidCrystal.h>
#include <LCD.h>
#include <I2CIO.h>
#include <FastIO.h>
#include <SoftwareSerial.h>
int temp;

#if (defined(__AVR__))
#include <avr/pgmspace.h>
#else
#include <pgmspace.h>
#endif
//#include <MemoryFree.h>
//#include <pgmStrToRAM.h>
//#include <ChipTemp.h>
#include "MyBlueTooth.h"
#include "LSGEEpromRW.h" 
#include <EEPROM.h> 
#include <StringFunctions.h>
#include "MySim900.h"
#include "ActivityManager.h"
#include <TimeLib.h>

unsigned long minutesConverter(uint16_t minutes);

char version[15] = "X01 1.00-RTM";


//ActivityManager* _delayForSignalStrength = new ActivityManager(30);

String _oldPassword = "";

String _newPassword = "";

//const byte _addressStartBufPhoneNumber = 1;
//
//const byte _addressStartBufTemperatureMax = 16;
//
//const byte _addressDBPhoneIsON = 52;
//
//const byte _addressStartBufPhoneNumberAlternative = 54;
//
//const byte _addressOffSetTemperature = 92;


unsigned long _disableCallDuration = minutesConverter(15);

unsigned long _disableCallTime = 0;

char _prefix[4] = "+39";

char _phoneNumber[11] = { '3','2','0','2','4','4','5','6','4','9','\0'};

char _phoneNumberAlternative[11];

String _whatIsHappened = "";

uint8_t _phoneNumbers = 1;

uint8_t _tempMax = 0;

unsigned int _offSetTempValue = 324.13;

//float _voltageValue = 0;
//
//float _voltageMinValue = 0;

unsigned long _millsStart = 0;

//const int BUFSIZEPHONENUMBER = 11;
//
//const int BUFSIZEPHONENUMBERALTERANATIVE = 11;;
//
//const int BUFSIZEDBPHONEON = 2;
//char _bufDbPhoneON[BUFSIZEDBPHONEON];
//
//const int BUFSIZETEMPERATUREMAX = 3;
//char _bufTemperatureMax[BUFSIZETEMPERATUREMAX];
//
//const int BUFSIZEOFFSETTEMPERATURE = 5;
//char _bufOffSetTemperature[BUFSIZEOFFSETTEMPERATURE];

char problematicDevice[4];  


//---------------------------------------------       PINS USED  Start --------------------------------

static const uint8_t softwareSerialExternalDevicesTxPort = A5;

static const uint8_t softwareSerialExternalDevicesRxPort = A4;

static const uint8_t softwareSerialExternalDevicesPinAlarm = A2;

static const byte _pin_powerLed = 13;

static const byte _pin_rxSIM900 = 7;

static const byte _pin_txSIM900 = 8;

//-----------------------------------------------------------------------------------------------------

//--------------------------------------------------PROGRAM MODE SECTION ------------------------------

//#define _HARDWARE_CODE

//#define _DEBUG

//bool _isBTEnable = true;

//bool _isBlueLedDisable = true;

bool _isDisableCall = false;

bool _isDisableCallWithTime = false;
//
//ActivityManager _delayForTemperature(2 * 60);

//ActivityManager _delayForVoltage(5 * 60);

//ActivityManager _delayForFreeRam(60);

#ifdef _DEBUG
ActivityManager _delayForSms(30);
#else
ActivityManager _delayForSms(2 * 60);
#endif

//-------------------------------------------------------------------------------------------------------

void setup()
{
    Serial.begin(9600);

#ifdef _DEBUG
    Serial.println(freeRam());
#endif // _DEBUG

    inizializePins();

    smsInit();

    _whatIsHappened = F("X");

#ifdef _DEBUG
    Serial.println(F("start."));
#endif // _DEBUG

    callSim900();

    blinkLed();
}

bool is_on_delete_all_sms = true;

void loop()
{
    while (digitalRead(softwareSerialExternalDevicesPinAlarm) == LOW) {
#ifdef _DEBUG
        Serial.println(F("Ext.Alarm"));
#endif // _DEBUG
        callSim900();
        getExternalDevices();
    }

    readIncomingSMS();

#ifdef _DEBUG
    if (_delayForFreeRam.IsDelayTimeFinished(true)) 
    {
        Serial.println(freeRam());
    }
#endif // _DEBUG

    /*internalTemperatureActivity();

    voltageActivity();*/
}

//to validate
void delete_all_sms()
{
    if (isPM() && is_on_delete_all_sms)
    {
        smsInit();
#ifdef _DEBUG
        Serial.println(F("del.all.sms"));
#endif // _DEBUG
        is_on_delete_all_sms = false;
    }
    else if (isAM() && !is_on_delete_all_sms)
    {
        is_on_delete_all_sms = true;
    }
}

void smsInit() {

    MySim900 mySim900(_pin_rxSIM900, _pin_txSIM900, false);

    delay(3000);

    mySim900.Begin(19200);

    delay(3000);

    mySim900.IsCallDisabled(false);

    mySim900.ATCommand("AT+CPMS=\"SM\"");

    delay(2000);

    mySim900.ATCommand("AT+CMGF=1");

    delay(2000);

    mySim900.ATCommand("AT+CMGD=1,4");

    delay(2000);
}

//void initilizeEEPromData()
//{
//    LSG_EEpromRW eepromRW;
//
//     #ifdef _HARDWARE_CODE
//     char hardware_code[4] = {};
//     eepromRW.eeprom_read_string(500, hardware_code,4);
//     Serial.print(F("\r\nhardware_code: "));Serial.println(hardware_code);
//    #endif 
//
//    eepromRW.eeprom_read_string(_addressStartBufPhoneNumber, _phoneNumber, BUFSIZEPHONENUMBER);
//
//    eepromRW.eeprom_read_string(_addressStartBufPhoneNumberAlternative, _phoneNumberAlternative, BUFSIZEPHONENUMBERALTERANATIVE);
//
//    eepromRW.eeprom_read_string(_addressDBPhoneIsON, _bufDbPhoneON, BUFSIZEDBPHONEON);
//    _phoneNumbers = atoi(&_bufDbPhoneON[0]);
//
//    eepromRW.eeprom_read_string(_addressStartBufTemperatureMax, _bufTemperatureMax, BUFSIZETEMPERATUREMAX);
//    _tempMax = atoi(_bufTemperatureMax);
//
//    eepromRW.eeprom_read_string(_addressOffSetTemperature, _bufOffSetTemperature, BUFSIZEOFFSETTEMPERATURE);
//    _offSetTempValue = atoi(_bufOffSetTemperature);
//
//
//}

void inizializePins()
{
    pinMode(_pin_powerLed, OUTPUT);
    pinMode(softwareSerialExternalDevicesPinAlarm, INPUT_PULLUP);
}

void callSim900()
{
    MySim900 mySim900(_pin_rxSIM900, _pin_txSIM900, false);

    delay(3000);

    mySim900.Begin(19200);

    delay(3000);


    if (_isDisableCallWithTime && _disableCallTime == 0) {
        _disableCallTime = millis() + _disableCallDuration;
    }

    if (_isDisableCallWithTime && (_disableCallTime >= millis())) {
        return;
    }
    else if (_isDisableCallWithTime) {


        //Serial.println(F("restore.call"));


        _disableCallTime = 0;

        _isDisableCallWithTime = false;
    }

    char phoneNumber[14];

    strcpy(phoneNumber, _prefix);

   

    if (_isDisableCall) { return; }

    if (_phoneNumbers == 1)
    {
        strcat(phoneNumber, _phoneNumber);
        //Serial.println(phoneNumber);
        mySim900.DialVoiceCall(phoneNumber);
    }

    if (_phoneNumbers == 2)
    {
        strcat(phoneNumber, _phoneNumberAlternative);
        mySim900.DialVoiceCall(phoneNumber);
    }

    if (_phoneNumbers == 3)
    {
        strcat(phoneNumber, _phoneNumber);
        mySim900.DialVoiceCall(phoneNumber);
        //delay(10000);
        unsigned long time1 = millis();
        String messageReceived = "";
        while (millis() - time1 < 30000)
        {
            if (mySim900.IsAvailable())
            {
                messageReceived = mySim900.ReadIncomingChars2();
                messageReceived.trim();
                //Serial.println(messageReceived);
                if (messageReceived.equals("BUSY"))
                {
                    //Serial.println("OCCUPATO");
                    mySim900.ATCommand("ATH");
                    memset(phoneNumber, 0, sizeof(phoneNumber));
                    strcpy(phoneNumber, _prefix);
                    strcat(phoneNumber, _phoneNumberAlternative);
                    mySim900.DialVoiceCall(phoneNumber);
                }

            }
        }
    }

    delay(10000);

    //mySim900.ReadIncomingChars2();

}

bool chechDevicesValue(char buffExternalDevices[100])
{
    bool isOnAlarm = false;
    //Serial.println(h);
    for (int i = 0; i < 100; i += 9)
    {
        int index = 0;
        //Serial.print("i :"); Serial.println(i);
        for (int ii = i; ii < i + 4; ii++)
        {
            /*Serial.print("ii :"); Serial.println(ii);
            Serial.print(h[ii]);*/
            if (buffExternalDevices[ii] == 'N')
            {
                //Serial.print(F("ALARM DEVICE :")); Serial.println(problematicDevice);
                isOnAlarm = true;
            }
            problematicDevice[index] = buffExternalDevices[ii];
            index++;
        }
        memset(problematicDevice, 0, sizeof(problematicDevice));
    }
    return isOnAlarm;
}

void getExternalDevices()
{
    SoftwareSerial softwareSerial(softwareSerialExternalDevicesRxPort, softwareSerialExternalDevicesTxPort);

    softwareSerial.begin(9600);

    bool isOnAlarm = false;

    delay(1500);

    softwareSerial.print("H");

    if (hour() < 10) { softwareSerial.print('0'); }
    softwareSerial.print(hour());
    if (minute() < 10) { softwareSerial.print('0'); }
    softwareSerial.print(minute());

    if (softwareSerial.available() > 0)
    {
        //Serial.println(F("got mess:"));
        char buffExtenalDevices[100] = {};
        softwareSerial.readStringUntil('*').toCharArray(buffExtenalDevices, 100);
        isOnAlarm = chechDevicesValue(buffExtenalDevices);
    }

    if (isOnAlarm)
    {
        //Serial.println("Fare una chiamata");
        callSim900();
    }
}

void blinkLed()
{
   /* if (_isBlueLedDisable) { return; }*/
    pinMode(_pin_powerLed, OUTPUT);
    for (uint8_t i = 0; i < 3; i++)
    {
        digitalWrite(_pin_powerLed, HIGH);
        delay(50);
        digitalWrite(_pin_powerLed, LOW);
        delay(50);
    }
}

//void internalTemperatureActivity()
//{
//    if (_delayForTemperature.IsDelayTimeFinished(true))
//    {
//        /*if (_isTemperatureCheckOn == 0) return;*/
//
//        /*ChipTemp* chipTemp = new ChipTemp();*/
//
//        if ((uint8_t)getTemp() > _tempMax)
//        {
//
//            _whatIsHappened = F("T");
//            Serial.println(F("temp.act"));
//            callSim900();
//        }
//        /*delete chipTemp;*/
//    }
//}

//void voltageActivity()
//{
//    if (_delayForVoltage.IsDelayTimeFinished(true))
//    {
//        _voltageValue = (5.10 / 1023.00) * analogRead(A1);
//        _voltageMinValue = 3.25;
//
//        if (_voltageValue < _voltageMinValue)
//        {
//            _whatIsHappened = F("V");
//            //Serial.println(F("volt.act"));
//            callSim900();
//        }
//    }
//}

void readIncomingSMS()
{
    if (!_delayForSms.IsDelayTimeFinished(true)) return;

#ifdef _DEBUG
    Serial.println(F("sms.func"));
#endif // _DEBUG

    MySim900 mySim900(_pin_rxSIM900, _pin_txSIM900, false);

    delay(3000);

    mySim900.Begin(19200);

    delay(3000);

    String smsResponse = "";

    String response = "";

    mySim900.ReadIncomingChars2();

    delay(2000);

    for (uint8_t index = 1; index < 4; index++)
    {
        char number[2] = { index + 48 ,'\0' };

        char commandFindSms[10] = "AT+CMGR=";

        strcat(commandFindSms, number);

        mySim900.ATCommand(commandFindSms);

        delay(4000);

        if (mySim900.IsAvailable())
        {
            response = mySim900.ReadIncomingChars2();
#ifdef _DEBUG
            Serial.print(F("#")); Serial.print(response); Serial.println(F("#"));
#endif // _DEBUG
            response.trim();

            if (response.indexOf("+CMGR:") != -1)
            {
                blinkLed();

                int index = response.lastIndexOf('"');
                smsResponse = response.substring(index + 3);
                index = smsResponse.lastIndexOf('\r\n');
                smsResponse = smsResponse.substring(0, index);

                //Serial.print(F("smsResponse :")); Serial.println(smsResponse);

                delay(1000);

                char commandSmsDelete[10] = "AT+CMGD=";

                strcat(commandSmsDelete, number);

                mySim900.ATCommand(commandSmsDelete);


                delay(3000);

                //used to change number by sms.
                if (response[0] != '#')
                {
                    if (response.substring(36, 46) != _phoneNumber &&
                        response.substring(51, 61) != _phoneNumber &&
                        response.substring(36, 46) != _phoneNumberAlternative &&
                        response.substring(51, 61) != _phoneNumberAlternative) {

                        //Serial.println(F("Num.err"));

                    }
                    else {
                        listOfSmsCommands(smsResponse);
                    }
                }
                else
                {
                    listOfSmsCommands(smsResponse);
                }

            }
        }


    }
}

void listOfSmsCommands(String command)
{
    command.trim();

    if (command.startsWith("H"))
    {

        String hour = command.substring(1, 3);
#ifdef _DEBUG
        Serial.print(hour); Serial.print(':');
#endif // _DEBUG
        String minute = (command.substring(3, 5));
#ifdef _DEBUG
        Serial.println(minute);
#endif // _DEBUG
        setTime(hour.toInt(), minute.toInt(), 1, 1, 1, 2019);
        callSim900();
    }
    //used to change number by sms.
    if (command.startsWith("#"))
    {
        command.substring(1).toCharArray(_phoneNumber, 11);
#ifdef _DEBUG
        Serial.print(F("num.changed : ")); Serial.println(_phoneNumber);
#endif // _DEBUG
        callSim900();
    }

    if (command == F("Ac"))
    {
        _isDisableCall = false;
        callSim900();
    }

    if (command == F("Dc"))
    {
        callSim900();
        _isDisableCall = true;
    }

    if (command == F("Dt"))
    {
        //Serial.println(F("Dis.call.time"));
        _isDisableCallWithTime = true;
    }

  /*  if (command == F("Al"))
    {
        _isBlueLedDisable = false;
        callSim900();
    }*/

    if (command == F("Ck"))
    {

        //Serial.println(F("test"));

        callSim900();
    }

    //if (command == F("Be"))
    //{

    //    //Serial.println(F("bten"));

    //    _isBTEnable = true;
    //}
}

double getTemp(void)
{
    unsigned int wADC;
    double t;

    // The internal temperature has to be used
    // with the internal reference of 1.1V.
    // Channel 8 can not be selected with
    // the analogRead function yet.

    // Set the internal reference and mux.
    ADMUX = (_BV(REFS1) | _BV(REFS0) | _BV(MUX3));
    ADCSRA |= _BV(ADEN);  // enable the ADC

    delay(20);            // wait for voltages to become stable.

    ADCSRA |= _BV(ADSC);  // Start the ADC

    // Detect end-of-conversion
    while (bit_is_set(ADCSRA, ADSC));

    // Reading register "ADCW" takes care of how to read ADCL and ADCH.
    wADC = ADCW;

    // The offset of 324.31 could be wrong. It is just an indication.
    t = (wADC - _offSetTempValue) / 1.22;

    // The returned temperature is in degrees Celsius.
    return (t);
}

//computes the free memory (from JeeLabs)
int freeRam() {
    int v;
    temp = (int)&v;
    return (int)&v - (__brkval == 0 ? (int)&__heap_start : (int)__brkval);
}

unsigned long minutesConverter(uint16_t minutes)
{
    return (unsigned long)minutes * 60UL * 1000UL;
}