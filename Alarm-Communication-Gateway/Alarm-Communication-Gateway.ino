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
#include <SoftwareSerial.h>
#include <ctype.h>
#include <string.h>
int temp;
#if (defined(__AVR__))
#include <avr/pgmspace.h>
#else
#include <pgmspace.h>
#endif
//#include <MemoryFree.h>
//#include <pgmStrToRAM.h>
//#include <ChipTemp.h>
#include "LSGEEpromRW.h" 
#include <EEPROM.h> 
#include "ActivityManager.h"
#include <TimeLib.h>

unsigned long minutesConverter(uint16_t minutes);

char version[15] = "X01 1.00-RTM";


//ActivityManager* _delayForSignalStrength = new ActivityManager(30);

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

char _phoneNumber[11] = { '3','2','0','2','4','4','5','6','4','9','\0' };

char _phoneNumberAlternative[11];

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

#ifdef _DEBUG
ActivityManager _delayForFreeRam(60);
ActivityManager _delayForSms(30);
#else
ActivityManager _delayForSms(2 * 60);
#endif

//-------------------------------------------------------------------------------------------------------

void setup() {
	Serial.begin(9600);

#ifdef _DEBUG
	Serial.println(freeRam());
#endif // _DEBUG

	inizializePins();

	smsInit();

#ifdef _DEBUG
	Serial.println(F("start."));
#endif // _DEBUG

	callSim900();

	blinkLed();
}

bool is_on_delete_all_sms = true;

void loop() {
	while (digitalRead(softwareSerialExternalDevicesPinAlarm) == LOW) {
#ifdef _DEBUG
		Serial.println(F("Ext.Alarm"));
#endif // _DEBUG
		callSim900();
		getExternalDevices();
	}

	readIncomingSMS();

#ifdef _DEBUG
	if (_delayForFreeRam.IsDelayTimeFinished(true)) {
		Serial.println(freeRam());
	}
#endif // _DEBUG

	/*internalTemperatureActivity();

	voltageActivity();*/
}

//to validate
void delete_all_sms() {
	if (isPM() && is_on_delete_all_sms) {
		smsInit();
#ifdef _DEBUG
		Serial.println(F("del.all.sms"));
#endif // _DEBUG
		is_on_delete_all_sms = false;
	}
	else if (isAM() && !is_on_delete_all_sms) {
		is_on_delete_all_sms = true;
	}
}

// Read one reply without a heap allocation. Keep draining if it exceeds the
// capacity; a partial modem reply must not be interpreted as a complete SMS.
bool readModemReply(SoftwareSerial& modem, char* reply, size_t capacity,
                    unsigned long timeoutMs) {
	size_t length = 0;
	bool overflow = false;
	const unsigned long started = millis();
	do {
		const int c = modem.read();
		if (c < 0) continue;
		if (c == 0 || length == capacity - 1) {
			overflow = true;
		} else {
			reply[length++] = static_cast<char>(c);
		}
	} while (millis() - started < timeoutMs);
	reply[length] = '\0';
	return length != 0 && !overflow;
}

char* trimText(char* value) {
	while (isspace(static_cast<unsigned char>(*value))) ++value;
	char* end = value + strlen(value);
	while (end != value && isspace(static_cast<unsigned char>(end[-1]))) --end;
	*end = '\0';
	return value;
}

void dialNumber(SoftwareSerial& modem, const char* number) {
	modem.print(F("ATD + "));
	modem.print(number);
	modem.println(';');
}

void smsInit() {

	SoftwareSerial modem(_pin_rxSIM900, _pin_txSIM900, false);

	delay(3000);

	modem.begin(19200);

	delay(3000);

	modem.println("AT+CPMS=\"SM\"");

	delay(2000);

	modem.println("AT+CMGF=1");

	delay(2000);

	modem.println("AT+CMGD=1,4");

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

void inizializePins() {
	pinMode(_pin_powerLed, OUTPUT);
	pinMode(softwareSerialExternalDevicesPinAlarm, INPUT_PULLUP);
}

void callSim900() {
	SoftwareSerial modem(_pin_rxSIM900, _pin_txSIM900, false);

	delay(3000);

	modem.begin(19200);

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

	if (_phoneNumbers == 1) {
		strcat(phoneNumber, _phoneNumber);
		//Serial.println(phoneNumber);
		dialNumber(modem, phoneNumber);
	}

	if (_phoneNumbers == 2) {
		strcat(phoneNumber, _phoneNumberAlternative);
		dialNumber(modem, phoneNumber);
	}

	if (_phoneNumbers == 3) {
		strcat(phoneNumber, _phoneNumber);
		dialNumber(modem, phoneNumber);
		//delay(10000);
		unsigned long time1 = millis();
		char messageReceived[64];
		while (millis() - time1 < 30000) {
			if (modem.available() > 0) {
				if (readModemReply(modem, messageReceived, sizeof(messageReceived), 30UL) &&
				    strcmp_P(trimText(messageReceived), PSTR("BUSY")) == 0) {
					//Serial.println("OCCUPATO");
					modem.println("ATH");
					memset(phoneNumber, 0, sizeof(phoneNumber));
					strcpy(phoneNumber, _prefix);
					strcat(phoneNumber, _phoneNumberAlternative);
					dialNumber(modem, phoneNumber);
				}

			}
		}
	}

	delay(10000);

}

// Records are nine bytes wide; only their first four bytes carry status.
bool hasExternalAlarm(const char* frame, size_t length) {
	for (size_t i = 0; i < length; i += 9) {
		for (size_t offset = 0; offset < 4 && i + offset < length; ++offset) {
			if (frame[i + offset] == 'N') return true;
		}
	}
	return false;
}

size_t readExternalFrame(SoftwareSerial& serial, char* frame, size_t capacity) {
	size_t length = 0;
	bool overflow = false;
	unsigned long lastByte = millis();
	while (millis() - lastByte < serial.getTimeout()) {
		const int c = serial.read();
		if (c < 0) continue;
		if (c == '*') break;
		lastByte = millis();
		if (c == 0 || length == capacity - 1) {
			overflow = true;
		} else {
			frame[length++] = static_cast<char>(c);
		}
	}
	frame[length] = '\0';
	return overflow ? 0 : length;
}

void getExternalDevices() {
	SoftwareSerial softwareSerial(softwareSerialExternalDevicesRxPort, softwareSerialExternalDevicesTxPort);

	softwareSerial.begin(9600);

	bool isOnAlarm = false;

	delay(1500);

	softwareSerial.print("H");

	if (hour() < 10) { softwareSerial.print('0'); }
	softwareSerial.print(hour());
	if (minute() < 10) { softwareSerial.print('0'); }
	softwareSerial.print(minute());

	if (softwareSerial.available() > 0) {
		//Serial.println(F("got mess:"));
		char buffExtenalDevices[100] = {};
		const size_t length = readExternalFrame(softwareSerial, buffExtenalDevices, sizeof(buffExtenalDevices));
		isOnAlarm = hasExternalAlarm(buffExtenalDevices, length);
	}

	if (isOnAlarm) {
		//Serial.println("Fare una chiamata");
		callSim900();
	}
}

void blinkLed() {
	/* if (_isBlueLedDisable) { return; }*/
	pinMode(_pin_powerLed, OUTPUT);
	for (uint8_t i = 0; i < 3; i++) {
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
//            //Serial.println(F("volt.act"));
//            callSim900();
//        }
//    }
//}

// Parse the sender field of a SIM900 text-mode +CMGR reply. Do not look
// for an authorized number in the SMS body or at a fixed response offset.
bool extractSms(char* reply, char*& sender, char*& message) {
	char* header = strstr_P(reply, PSTR("+CMGR:"));
	if (!header || (header != reply && header[-1] != '\r' && header[-1] != '\n')) return false;
	char* lineEnd = strpbrk(header, "\r\n");
	if (!lineEnd) return false;
	char* body = lineEnd;
	while (*body == '\r' || *body == '\n') ++body;
	*lineEnd = '\0';
	char* status = strchr(header, '"');
	if (!status) return false;
	char* statusEnd = strchr(status + 1, '"');
	if (!statusEnd) return false;
	char* number = strchr(statusEnd + 1, '"');
	if (!number) return false;
	char* numberEnd = strchr(number + 1, '"');
	if (!numberEnd || numberEnd == number + 1) return false;
	char* bodyEnd = strpbrk(body, "\r\n");
	if (!bodyEnd) return false; // Reject incomplete replies.
	*numberEnd = '\0';
	*bodyEnd = '\0';
	sender = number + 1;
	message = trimText(body);
	return *message != '\0';
}

bool isAuthorizedSmsSender(const char* sender) {
	if (strncmp(sender, _prefix, sizeof(_prefix) - 1) == 0) {
		sender += sizeof(_prefix) - 1;
	}
	return *sender != '\0' &&
	       (strcmp(sender, _phoneNumber) == 0 ||
	        (_phoneNumberAlternative[0] != '\0' && strcmp(sender, _phoneNumberAlternative) == 0));
}

void listOfSmsCommands(const char* command);

void readIncomingSMS() {
	if (!_delayForSms.IsDelayTimeFinished(true)) return;

#ifdef _DEBUG
	Serial.println(F("sms.func"));
#endif
	SoftwareSerial modem(_pin_rxSIM900, _pin_txSIM900, false);
	delay(3000);
	modem.begin(19200);
	delay(3000);
	while (modem.read() >= 0) {}
	delay(2000);

	char reply[256];
	for (uint8_t index = 1; index < 4; ++index) {
		while (modem.read() >= 0) {}
		modem.print(F("AT+CMGR="));
		modem.println(index);
		if (!readModemReply(modem, reply, sizeof(reply), 4000UL)) continue;

		char* sender = nullptr;
		char* message = nullptr;
		if (!extractSms(reply, sender, message)) continue;

		blinkLed();
		delay(1000);
		modem.print(F("AT+CMGD="));
		modem.println(index);
		delay(3000);

		if (isAuthorizedSmsSender(sender)) {
			listOfSmsCommands(message);
			// A call made by the command may have changed the active listener.
			modem.listen();
		}
	}
}

bool parseSmsTime(const char* command, uint8_t& hours, uint8_t& minutes) {
	if (command[0] != 'H' || strlen(command) != 5) return false;
	for (uint8_t i = 1; i < 5; ++i) {
		if (command[i] < '0' || command[i] > '9') return false;
	}
	hours = (command[1] - '0') * 10 + command[2] - '0';
	minutes = (command[3] - '0') * 10 + command[4] - '0';
	return hours < 24 && minutes < 60;
}

void listOfSmsCommands(const char* command) {
	uint8_t hours, minutes;
	if (parseSmsTime(command, hours, minutes)) {
#ifdef _DEBUG
		if (hours < 10) Serial.print('0');
		Serial.print(hours);
		Serial.print(':');
		if (minutes < 10) Serial.print('0');
		Serial.println(minutes);
#endif
		setTime(hours, minutes, 1, 1, 1, 2019);
		callSim900();
	} else if (command[0] == '#') {
		const char* number = command + 1;
		const size_t length = strlen(number);
		if (length != sizeof(_phoneNumber) - 1) return;
		for (size_t i = 0; i < length; ++i) {
			if (number[i] < '0' || number[i] > '9') return;
		}
		memcpy(_phoneNumber, number, length + 1);
		callSim900();
	} else if (strcmp_P(command, PSTR("Ac")) == 0) {
		_isDisableCall = false;
		callSim900();
	} else if (strcmp_P(command, PSTR("Dc")) == 0) {
		callSim900();
		_isDisableCall = true;
	} else if (strcmp_P(command, PSTR("Dt")) == 0) {
		_isDisableCallWithTime = true;
	} else if (strcmp_P(command, PSTR("Ck")) == 0) {
		callSim900();
	}
}

double getTemp(void) {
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

unsigned long minutesConverter(uint16_t minutes) {
	return (unsigned long)minutes * 60UL * 1000UL;
}
