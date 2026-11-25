/**
 * @file DevLab_GT365xx.cpp
 * @brief DevLab GT365xx light sensor (LDR) driver over DDP/I2C.
 *
 * @author Jonathan Mejorado
 * @organization UNIT Electronics MX
 */

#include "DevLab_GT365xx.h"

bool DevLab_GT365xx::begin() {
    _verified = false;
    _bus.setClock(_clock);
    _busReady = _bus.begin();
    if (!_busReady) return false;
    return (_verified = _ddp.matchesExpectedDevice(_address, &_info));
}

bool DevLab_GT365xx::begin(uint8_t sdaPin, uint8_t sclPin, uint32_t clock) {
    _verified = false;
    _clock = clock;
    _bus.setClock(_clock);
    _busReady = _bus.begin(sdaPin, sclPin);
    if (!_busReady) return false;
    return (_verified = _ddp.matchesExpectedDevice(_address, &_info));
}

bool DevLab_GT365xx::beginRecovered(uint8_t sdaPin, uint8_t sclPin, uint32_t timeoutUs, bool restart) {
    _verified = false;
    _bus.setClock(_clock);
    _busReady = _bus.beginRecovered(sdaPin, sclPin, timeoutUs, restart);
    if (!_busReady) return false;
    return (_verified = _ddp.matchesExpectedDevice(_address, &_info));
}

void DevLab_GT365xx::printInfo(Print &out) const {
    DevLabDDP::printDeviceInfo(out, _address, _info, _ddp.expectedDeviceId());
}

bool DevLab_GT365xx::readRaw(uint16_t &rawValue) {
    if (!_verified) return false;

    uint8_t bytes[2];
    if (!_ddp.readCommand(_address, CMD_READ_ADC0, bytes, 2U,_kAdcResponseDelayMs)) {
        return false;
    }
    rawValue = (uint16_t)bytes[0] | ((uint16_t)bytes[1] << 8);
    return true;
}

bool DevLab_GT365xx::readPercentage(float &percentage) {
  uint16_t raw;
  if (!readRaw(raw)) return false;
  percentage = (raw * 100.0f) / 4095.0f;
  return true;
}

bool DevLab_GT365xx::readInvertRaw(uint16_t &invertedValue) {
    uint16_t raw;
    if (!readRaw(raw)) return false;
    raw = (~raw) & 0x0FFFU;
    invertedValue = raw;
    return true;
}

bool DevLab_GT365xx::readInvertPercentage(float &percentage) {
    uint16_t inverted;
    if (!readInvertRaw(inverted)) return false;
    percentage = (inverted * 100.0f) / 4095.0f;
    return true;
}

bool DevLab_GT365xx::validAveraging(uint8_t samples) {
    return samples == 1U || samples == 4U || samples == 8U ||
           samples == 16U || samples == 24U;
}

bool DevLab_GT365xx::writeStagedValue(uint8_t selector, uint8_t value, uint8_t ackCode) {
    uint8_t ack = 0U;
    if (!_ddp.readCommand(_address, selector, &ack, 1U, _kStageAckDelayMs) ||
        (ack & 0x0FU) != ackCode) {
        return false;
    }
    ack = 0U;
    if (!_ddp.readCommand(_address, value, &ack, 1U, _kStoreAckDelayMs) ||
        (ack & 0x0FU) != ackCode) {
        return false;
    }
    return true;
}

bool DevLab_GT365xx::setAveraging(uint8_t samples, bool waitForFill) {
    if (!_verified || !validAveraging(samples)) return false;
    if (!writeStagedValue(CMD_SET_ADC_AVERAGING, samples, RESP_ADC_AVERAGING_SET)) {
        return false;
    }
    if (waitForFill) delay((uint32_t)samples * _kAdcSampleIntervalMs);
    return true;
}

bool DevLab_GT365xx::readAveraging(uint8_t &samples) {
    if (!_verified) return false;
    uint8_t value = 0U;
    if (!_ddp.readCommand(_address, CMD_GET_ADC_AVERAGING, &value, 1U, _kConfigReadDelayMs) ||
        !validAveraging(value)) {
        return false;
    }
    samples = value;
    return true;
}

bool DevLab_GT365xx::setPulseTime(uint16_t milliseconds) {
    if (!_verified || milliseconds % _kPulseUnitMs != 0U) return false;
    const uint16_t units = milliseconds / _kPulseUnitMs;
    if (units < _kPulseUnitsMin || units > _kPulseUnitsMax) return false;
    return writeStagedValue(CMD_SET_TOGGLE_TIME, (uint8_t)units, RESP_TOGGLE_TIME_SET);
}

bool DevLab_GT365xx::readPulseTime(uint16_t &milliseconds) {
    if (!_verified) return false;
    uint8_t units = 0U;
    if (!_ddp.readCommand(_address, CMD_GET_TOGGLE_TIME, &units, 1U, _kConfigReadDelayMs) ||
        units < _kPulseUnitsMin || units > _kPulseUnitsMax) {
        return false;
    }
    milliseconds = (uint16_t)units * _kPulseUnitMs;
    return true;
}

bool DevLab_GT365xx::sendLedCommand(uint8_t command, uint8_t ackCode) {
    if (!_verified) return false;
    uint8_t ack = 0U;
    if (!_ddp.readCommand(_address, command, &ack, 1U, _kLedAckDelayMs)) {
        return false;
    }
    return (ack & 0x0FU) == ackCode;
}

bool DevLab_GT365xx::ledOn() {
    return sendLedCommand(CMD_USRLED_ON, RESP_USRLED_ON);
}

bool DevLab_GT365xx::ledOff() {
    return sendLedCommand(CMD_USRLED_OFF, RESP_USRLED_OFF);
}

bool DevLab_GT365xx::ledPulse() {
    return sendLedCommand(CMD_USRLED_TOGGLE, RESP_USRLED_TOGGLE);
}
