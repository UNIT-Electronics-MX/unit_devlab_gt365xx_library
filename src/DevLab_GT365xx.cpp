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
    if (!ensureVerified()) return false;

    uint8_t bytes[2];
    if (!query(CMD_READ_ADC0, bytes, 2U,_kAdcResponseDelayMs)) {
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
    if (!query(selector, &ack, 1U, _kStageAckDelayMs) ||
        (ack & 0x0FU) != ackCode) {
        return false;
    }
    ack = 0U;
    if (!query(value, &ack, 1U, _kStoreAckDelayMs) ||
        (ack & 0x0FU) != ackCode) {
        return false;
    }
    return true;
}

bool DevLab_GT365xx::setAveraging(uint8_t samples, bool waitForFill) {
    if (!ensureVerified() || !validAveraging(samples)) return false;
    if (!writeStagedValue(CMD_SET_ADC_AVERAGING, samples, RESP_ADC_AVERAGING_SET)) {
        return false;
    }
    if (waitForFill) delay((uint32_t)samples * _kAdcSampleIntervalMs);
    return true;
}

bool DevLab_GT365xx::readAveraging(uint8_t &samples) {
    if (!ensureVerified()) return false;
    uint8_t value = 0U;
    if (!query(CMD_GET_ADC_AVERAGING, &value, 1U, _kConfigReadDelayMs) ||
        !validAveraging(value)) {
        return false;
    }
    samples = value;
    return true;
}

bool DevLab_GT365xx::setPulseTime(uint16_t milliseconds) {
    if (!ensureVerified() || milliseconds % _kPulseUnitMs != 0U) return false;
    const uint16_t units = milliseconds / _kPulseUnitMs;
    if (units < _kPulseUnitsMin || units > _kPulseUnitsMax) return false;
    return writeStagedValue(CMD_SET_TOGGLE_TIME, (uint8_t)units, RESP_TOGGLE_TIME_SET);
}

bool DevLab_GT365xx::readPulseTime(uint16_t &milliseconds) {
    if (!ensureVerified()) return false;
    uint8_t units = 0U;
    if (!query(CMD_GET_TOGGLE_TIME, &units, 1U, _kConfigReadDelayMs) ||
        units < _kPulseUnitsMin || units > _kPulseUnitsMax) {
        return false;
    }
    milliseconds = (uint16_t)units * _kPulseUnitMs;
    return true;
}

bool DevLab_GT365xx::sendLedCommand(uint8_t command, uint8_t ackCode) {
    if (!ensureVerified()) return false;
    uint8_t ack = 0U;
    if (!query(command, &ack, 1U, _kLedAckDelayMs)) {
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

bool DevLab_GT365xx::ensureVerified(){
    if(_verified) return true;

    if(!_busReady) return false;

    uint32_t now = millis();

    if(now - _lastVerifyMs < 500) return false;

    _lastVerifyMs = now;
    
    return (_verified = _ddp.matchesExpectedDevice(_address, &_info));
}


bool DevLab_GT365xx::changeAddress(uint8_t newAddress){
    if(newAddress < 0x08 ||  newAddress > 0x77 ) return false;

    if(!ensureVerified())return false;

    if(newAddress == address()) return true;

    if(_bus.ping(newAddress)) return false;

    bool result = _ddp.setI2cAddress(_address,newAddress);

    if(!result){
        result = _ddp.matchesExpectedDevice(newAddress);
    }

    if(result) _address = newAddress;

    return result;
}

bool DevLab_GT365xx::setAddress(uint8_t address){
    if(address < 0x08 ||  address > 0x77 ) return false;

    _address = address;

    _verified = false;

    _lastVerifyMs = millis() - 500;
    
    return ensureVerified();
}

uint8_t DevLab_GT365xx::findDevices(uint8_t *list, uint8_t maxCount){
    
    uint8_t total = 0;
    
    if(!_busReady) return 0;

    for(uint8_t address = 0x08U; address <= 0x77U && total < maxCount; ++address){
        if(_bus.ping(address) && _ddp.matchesExpectedDevice(address)){
            list[total] = address;
            total = total + 1;
        }
    }

    return total;
}

bool DevLab_GT365xx::locate() {
    if (setAddress(_address)) return true;

    // Adopt a sensor found on the bus only when there is no ambiguity.
    uint8_t found[2];
    if (findDevices(found, 2U) != 1U) return false;
    return setAddress(found[0]);
}

bool DevLab_GT365xx::resetFactoryAddress() {
    if (!ensureVerified()) return false;

    // Another device already at the factory address would collide.
    if (_address != kFactoryAddress && _bus.ping(kFactoryAddress)) return false;

    uint8_t ack = 0U;
    if (!query(CMD_RESET_FACTORY, &ack, 1U, _kFactoryResetDelayMs) ||
        (ack & 0x0FU) != RESP_FACTORY_RESET) {
        return false;
    }

    // The restored address takes effect after a restart.
    if (!_ddp.reset(_address)) return false;
    delay(_kRestartDelayMs);

    return setAddress(kFactoryAddress);
}

 bool DevLab_GT365xx::query(uint8_t command, uint8_t *data, uint8_t length, uint16_t delayMs){
    if(_ddp.readCommand(_address, command, data, length, delayMs)) return true;
    _verified = false;
    return false;
 }