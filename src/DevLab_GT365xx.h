/**
 * @file DevLab_GT365xx.h
 * @brief DevLab GT365xx light sensor (LDR) driver over DDP/I2C.
 *
 * @author Jonathan Mejorado
 * @organization UNIT Electronics MX
 */

#ifndef DEVLAB_GT365xx_H
#define DEVLAB_GT365xx_H

#pragma once

#include "DevLabDDP.h"
#include "DevLabDDPConsole.h"
#include "DevLab_I2C_Orchestrator.h"

#ifndef CMD_USRLED_ON
#error "DevLab_GT365xx requires a newer DevLabDDP (user LED commands). Update DevLabDDP in the Library Manager."
#endif


class DevLab_GT365xx 
{
public:
    /** I2C address of the sensor as shipped, and after resetFactoryAddress(). */
    static constexpr uint8_t kFactoryAddress = 0x26U;

    explicit DevLab_GT365xx(TwoWire &wire = Wire, uint8_t address = kFactoryAddress, uint32_t clock = 400000UL)
    : _bus(wire, clock), _ddp(_bus, DevLabDDP::DEVICE_GT36537), _address(address), _clock(clock) {}

    bool begin();
    bool begin(uint8_t sdaPin, uint8_t sclPin, uint32_t clock = 400000UL);
    bool beginRecovered(uint8_t sdaPin, uint8_t sclPin, uint32_t timeoutUs = 20000, bool restart = false);
    bool readRaw(uint16_t &rawValue);
    bool readPercentage(float &percentage);
    bool readInvertRaw(uint16_t &invertedValue);
    bool readInvertPercentage(float &percentage);

    /**
     * Selects how many 20 ms ADC samples the device averages (moving window).
     * Accepted values: 1, 4, 8, 16 or 24. The value is stored in the device and
     * kept after a power cycle, so call it as an occasional configuration step.
     * Storing a new window clears the device's average, which refills at one
     * sample per 20 ms. With waitForFill = true the call blocks for
     * samples * 20 ms so the next reading is already a full average.
     */
    bool setAveraging(uint8_t samples, bool waitForFill = true);

    /** Reads the active averaging window (1, 4, 8, 16 or 24 samples). */
    bool readAveraging(uint8_t &samples);

    /**
     * Sets the duration of the built-in indicator pulse, in milliseconds.
     * Accepted values: 25 to 1000 in steps of 25 (other values return false).
     * The value is stored in the device and kept after a power cycle.
     */
    bool setPulseTime(uint16_t milliseconds);

    /** Reads the stored pulse duration in milliseconds (25 to 1000). */
    bool readPulseTime(uint16_t &milliseconds);

    /**
     * Built-in indicator LED (PB5). Each call returns true only when the
     * device acknowledges the command. The device cannot report whether the
     * LED is currently lit, so there is no state read-back.
     */

    /** Turns the indicator LED on and leaves it on. */
    bool ledOn();

    /** Turns the indicator LED off. */
    bool ledOff();

    /**
     * Lights the indicator LED for the stored pulse time (see setPulseTime)
     * and turns it off by itself. Returns false while a previous pulse is
     * still running.
     */
    bool ledPulse();


    bool busReady() const { return _busReady; }
    bool isConnected() { return ensureVerified(); }
    const DevLabDDP::DeviceInfo &deviceInfo() const { return _info; }
    void printInfo(Print &out = Serial) const;


    /* I2C address management */

    /** Address this object currently talks to. */
    uint8_t address() const{return _address;};

    /** Talks to the sensor at another address. Does not change the sensor. */
    bool setAddress(uint8_t address);

    /**
     * Connects to the sensor even if its address was changed: tries the current
     * address first and otherwise searches the bus. Returns false when no
     * sensor, or more than one, is found. Do not use it with several sensors
     * on the same bus; give each object its own address instead.
     */
    bool locate();

    /** Stores a new address (0x08..0x77) in the sensor. */
    bool changeAddress(uint8_t newAddress);

    /**
     * Restores kFactoryAddress and restarts the sensor. Other settings are
     * kept. Returns false if another device already uses that address.
     */
    bool resetFactoryAddress();

    /** Writes the addresses of the GT36537 sensors on the bus into list. */
    uint8_t findDevices(uint8_t *list, uint8_t maxCount);

    DevLabDDP::Master &protocol() { return _ddp; }
    DevLab_I2C_Orchestrator &bus() { return _bus; }


    private:
    DevLab_I2C_Orchestrator _bus;
    DevLabDDP::Master _ddp;
    static constexpr uint16_t _kAdcResponseDelayMs = 2U;
    static constexpr uint16_t _kConfigReadDelayMs = 5U;
    static constexpr uint16_t _kStageAckDelayMs = 10U;
    static constexpr uint16_t _kStoreAckDelayMs = 20U;
    static constexpr uint16_t _kLedAckDelayMs = 2U;
    static constexpr uint16_t _kFactoryResetDelayMs = 100U;
    static constexpr uint16_t _kRestartDelayMs = 300U;
    static constexpr uint32_t _kAdcSampleIntervalMs = 20U;
    static constexpr uint16_t _kPulseUnitMs = 25U;
    static constexpr uint16_t _kPulseUnitsMin = 1U;
    static constexpr uint16_t _kPulseUnitsMax = 40U;

    // Two-step DDP setter: the selector is acknowledged first, then the value
    // is written and acknowledged again once the device has stored it.
    bool writeStagedValue(uint8_t selector, uint8_t value, uint8_t ackCode);
    static bool validAveraging(uint8_t samples);
    bool query(uint8_t command, uint8_t *data, uint8_t length, uint16_t delayMs);
    // Sends a one-byte LED command and checks the acknowledgement code.
    bool sendLedCommand(uint8_t command, uint8_t ackCode);

    bool ensureVerified();
    uint32_t _lastVerifyMs = 0;
    uint8_t _address;
    uint32_t _clock;
    bool _busReady = false;
    bool _verified = false;
    DevLabDDP::DeviceInfo _info;
};


#endif
