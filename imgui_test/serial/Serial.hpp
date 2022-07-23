#pragma once
#include "rs232.h"
#include <stdlib.h>
#include <stdio.h>
#include<iostream>
#include <fcntl.h>
#ifdef _WIN32
#include <Windows.h>
#else
#include <unistd.h>
#endif

class Serial {

	uint32_t com_{0};

public:
	Serial(){};
	Serial(uint32_t com) {
		com_ = com-1;
	};
	~Serial() {
	
	};

	struct intervals
	{
		uint32_t ReadIntervalTimeout;          /* Maximum time between read chars. */
		uint32_t ReadTotalTimeoutMultiplier;   /* Multiplier of characters.        */
		uint32_t ReadTotalTimeoutConstant;     /* Constant in milliseconds.        */
		uint32_t WriteTotalTimeoutMultiplier;  /* Multiplier of characters.        */
		uint32_t WriteTotalTimeoutConstant;    /* Constant in milliseconds.        */
	};

	auto OpenComport(uint32_t baudrate,
		const char* mode, uint32_t flowctrl, intervals time)->int {
		//check for to be valid amount
		uint32_t ReadIntervalTimeout = (256. * 8. / baudrate) * 100. * 1.5;
		if (time.ReadIntervalTimeout < 40)
			time.ReadIntervalTimeout = 40;
		else if (ReadIntervalTimeout > time.ReadIntervalTimeout)
			ReadIntervalTimeout = time.ReadIntervalTimeout;

		uint32_t ReadTotalTimeoutConstant = (256. * 8. / baudrate) * 1000. * 10;
		if (time.ReadTotalTimeoutConstant < 1000)
			time.ReadTotalTimeoutConstant = 1000;
		else if (ReadTotalTimeoutConstant > time.ReadTotalTimeoutConstant)
			time.ReadTotalTimeoutConstant = ReadTotalTimeoutConstant;

		return RS232_OpenComport2(com_, baudrate, mode, flowctrl,
			{ time.ReadIntervalTimeout,time.ReadTotalTimeoutMultiplier,
			time.ReadTotalTimeoutConstant ,time.WriteTotalTimeoutMultiplier,
			time.WriteTotalTimeoutConstant});

	}
	auto PollComport(unsigned char* buf, uint32_t size) ->int {
		return RS232_PollComport(com_, buf,size);
	}
	auto SendByte(unsigned char byte) ->int {
		return RS232_SendByte(com_, byte);
	}
	auto SendBuf(const char* buf, uint32_t size)->int {
		return RS232_SendBuf(com_, (unsigned char *)buf, size);
	}
	auto CloseComport()->void {
		RS232_CloseComport(com_);
	}
};
