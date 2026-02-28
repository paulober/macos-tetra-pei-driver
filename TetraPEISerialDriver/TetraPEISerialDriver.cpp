/*
 * Copyright 2026 Paul Oberosler

 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at

 *    http://www.apache.org/licenses/LICENSE-2.0

 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <os/log.h>
#include <DriverKit/OSNumber.h>
#include <DriverKit/OSString.h>
#include <DriverKit/OSDictionary.h>
#include <DriverKit/OSCollections.h>
#include <DriverKit/IOUserServer.h>
#include <DriverKit/IOLib.h>
#include <USBDriverKit/USBDriverKit.h>
#include <USBSerialDriverKit/USBSerialDriverKit.h>

#include "TetraPEISerialDriver.h"

// IVars-Definition
struct TetraPEISerialDriver_IVars {
    IOUSBHostInterface* interface   = nullptr;
    IOUSBHostPipe*      bulkIn      = nullptr;
    IOUSBHostPipe*      bulkOut     = nullptr;
    
    uint8_t             ifnum       = 0xFF;
    
    // activate reentrancy
    bool                activating  = false;
    bool                active      = false;
};

#define _interface  ivars->interface
#define _bulkIn     ivars->bulkIn
#define _bulkOut    ivars->bulkOut
#define _ifnum      ivars->ifnum

/* init
 *
 * Initializes the object by allocating memory for its instance variables.
 */
bool TetraPEISerialDriver::init()
{
    if (!super::init()) {
        return false;
    }
    
    ivars = IONewZero(TetraPEISerialDriver_IVars, 1);
    if (!ivars) {
        return false;
    }
    
    return true;
}

/* free
 *
 * Releases the memory for the object's instance variables.
 */
void TetraPEISerialDriver::free()
{
    // resources have been cleared in HwDeactivate and stop
    IOSafeDeleteNULL(ivars, TetraPEISerialDriver_IVars, 1);
    super::free();
}

static OSString *kBInterfaceNumberKey = nullptr;
static OSString *kBSDTypeKey          = nullptr;
static OSString *kTTYBaseNameKey      = nullptr;
static OSString *kTTYSuffixKey        = nullptr;
static OSString *kTTYDeviceKey        = nullptr;

static void InitKeys()
{
    if (kBInterfaceNumberKey) return;
    kBInterfaceNumberKey = OSString::withCString("bInterfaceNumber");
    kBSDTypeKey          = OSString::withCString("IOSerialBSDClientType");
    kTTYBaseNameKey      = OSString::withCString("IOTTYBaseName");
    kTTYSuffixKey        = OSString::withCString("IOTTYSuffix");
}

static uint8_t ReadInterfaceNumber(IOService *provider)
{
    InitKeys();

    uint8_t ifnum = 0;
    OSDictionary *props = nullptr;

    if (provider->CopyProperties(&props) == kIOReturnSuccess && props) {
        if (OSObject *o = props->getObject(kBInterfaceNumberKey)) {
            if (auto n = OSDynamicCast(OSNumber, o)) {
                ifnum = n->unsigned8BitValue();
            }
        }
        props->release();
    }

    return ifnum;
}

/// Custom Serial Naming
kern_return_t TetraPEISerialDriver::ApplyTTYProperties()
{
    OSDictionary *dict;
    const char *suffix;
    OSString* s1;
    
    // Naming-Properties setzen
    dict = OSDictionary::withCapacity(4);
    if (!dict) return kIOReturnNoMemory;

    s1 = OSString::withCString("IOSerialStream");
    dict->setObject(kBSDTypeKey,     s1);
    s1->release();
    s1 = OSString::withCString("tpg2200");
    dict->setObject(kTTYBaseNameKey, s1);
    s1->release();

    suffix = (_ifnum == 0) ? "pei0" : "pei1";
    s1 = OSString::withCString(suffix);
    dict->setObject(kTTYSuffixKey, s1);
    s1->release();

    SetProperties(dict);
    dict->release();
    
    return kIOReturnSuccess;
}

kern_return_t
IMPL(TetraPEISerialDriver, Start)
{
    kern_return_t ret;

    // Call super's Start
    ret = super::Start(provider, SUPERDISPATCH);
    if (ret != kIOReturnSuccess) {
        goto exit;
    }

    // remember provider as IOUSBHostInterface (for HwActivate)
    _interface = OSDynamicCast(IOUSBHostInterface, provider);
    if (_interface == nullptr) {
        os_log(OS_LOG_DEFAULT, "TetraPEISerialDriver: Provider is not IOUSBHostInterface");
        ret = kIOReturnUnsupported;
        goto fail;
    }
    
    ivars->ifnum = ReadInterfaceNumber(provider);
    ApplyTTYProperties();

    // Register driver as an available service.
    ret = RegisterService();
    if (ret == kIOReturnSuccess) {
        os_log(OS_LOG_DEFAULT, "TetraPEISerialDriver: registered service successfully.");
        goto exit;
    }
    
fail:
    Stop_Impl(provider);
    
exit:
    return ret;
}

kern_return_t
IMPL(TetraPEISerialDriver, Stop)
{
    os_log(OS_LOG_DEFAULT, "TetraPEISerialDriver: Stopping...");
    
    // to be safe
    OSObjectSafeReleaseNULL(_bulkIn);
    OSObjectSafeReleaseNULL(_bulkOut);
    
    _interface = nullptr;
    ivars->activating = false;
    ivars->active = false;
    
    super::Stop(provider, SUPERDISPATCH);
    return kIOReturnSuccess;
}

kern_return_t
IMPL(TetraPEISerialDriver, HwActivate)
{
    kern_return_t ret = kIOReturnSuccess;
    
    const IOUSBConfigurationDescriptor* cfgDesc = nullptr;
    const IOUSBInterfaceDescriptor* ifDesc = nullptr;
    const IOUSBEndpointDescriptor* epDesc = nullptr;
    const IOUSBDescriptorHeader* current = nullptr;
    
    int16_t bulkInAddr = -1;
    int16_t bulkOutAddr = -1;
    
    if (ivars->activating) {
        //os_log(OS_LOG_DEFAULT, "HwActivate: re-entrant call blocked (activating)");
        return kIOReturnBusy;
    } else if (ivars->active) {
        //os_log(OS_LOG_DEFAULT, "HwActivate: already active");
        return kIOReturnSuccess;
    } else if (_interface == nullptr) {
        return kIOReturnNoDevice;
    }
    ivars->activating = true;
    
    ret = super::HwActivate(SUPERDISPATCH);
    if (ret != kIOReturnSuccess)
        goto done;
    
    if (_bulkIn || _bulkOut) {
        OSObjectSafeReleaseNULL(_bulkIn);
        OSObjectSafeReleaseNULL(_bulkOut);
    }
    
    // get bEndpointAddress fields from IOUSBEndpointDescriptor structures for in and out
    cfgDesc = _interface->CopyConfigurationDescriptor();
    if (!cfgDesc) {
        // or invalid or no media
        ret = kIOReturnIOError;
        goto done;
    }
    
    ifDesc = _interface->GetInterfaceDescriptor(cfgDesc);
    if (!ifDesc) {
        ret = kIOReturnIOError;
        goto done;
    }
    
    current = (const IOUSBDescriptorHeader*)ifDesc;
    while ((epDesc = IOUSBGetNextEndpointDescriptor(cfgDesc, ifDesc, current))) {
        // advance iterator
        // endpoint descriptors begin with the header fields therefore we can
        // safely pass the epDesc pointer as a header pointer
        current = (const IOUSBDescriptorHeader*)epDesc;
        
        if (IOUSBGetEndpointType(epDesc) != kIOUSBEndpointTypeBulk)
            continue;
        
        uint8_t epDir = IOUSBGetEndpointDirection(epDesc);
        uint8_t epAddr = IOUSBGetEndpointAddress(epDesc);
        
        if (epDir == kIOUSBEndpointDirectionIn) {
            bulkInAddr = (int16_t)epAddr;
        } else if (epDir == kIOUSBEndpointDirectionOut) {
            bulkOutAddr = (int16_t)epAddr;
        }
        
        //os_log(OS_LOG_DEFAULT, "bulk ep: addr=0x%02x, dir=%s",
        //       epAddr, epDir == kIOUSBEndpointDirectionIn ? "In" : "Out");
        if (bulkInAddr != -1 && bulkOutAddr != -1)
            break;
    }
    
    if (bulkInAddr == -1 || bulkOutAddr == -1) {
        ret = kIOReturnInvalid;
        goto done;
    }
        
    // open pipes
    ret = _interface->CopyPipe((uint8_t)bulkOutAddr, &_bulkOut);
    if (ret != kIOReturnSuccess || !_bulkOut) {
        ret = kIOReturnIOError;
        goto fail;
    }
    
    ret = _interface->CopyPipe((uint8_t)bulkInAddr, &_bulkIn);
    if (ret != kIOReturnSuccess || !_bulkIn) {
        ret = kIOReturnIOError;
        goto fail;
    }
    
    ivars->active = true;
    goto done;
    
fail:
    OSObjectSafeReleaseNULL(_bulkIn);
    OSObjectSafeReleaseNULL(_bulkOut);
    super::HwDeactivate(SUPERDISPATCH);
    
done:
    if (cfgDesc) {
        IOFree((void*)cfgDesc, cfgDesc->wTotalLength);
        cfgDesc = nullptr;
    }
    ivars->activating = false;
    return ret;
}

kern_return_t
IMPL(TetraPEISerialDriver, HwDeactivate)
{
    if (!ivars->active) return super::HwDeactivate(SUPERDISPATCH);
    
    // maybe _bulkIn->Abort(0, kIOReturnAborted, this);
    OSObjectSafeReleaseNULL(_bulkIn);
    // maybe _bulkOut->Abort(0, kIOReturnAborted, this);
    OSObjectSafeReleaseNULL(_bulkOut);

    ivars->active = false;
    ivars->activating = false;
    
    os_log(OS_LOG_DEFAULT, "TetraPEISerialDriver: Deactivated...");
    return super::HwDeactivate(SUPERDISPATCH);
}

kern_return_t
IMPL(TetraPEISerialDriver, HwGetModemStatus)
{
    if (cts) *cts = true;
    if (dsr) *dsr = true;
    if (ri)  *ri  = false;
    if (dcd) *dcd = true;
    return kIOReturnSuccess;
}

void TetraPEISerialDriver::handleRxPacket(uint8_t *&packet, uint32_t &size)
{
    os_log(OS_LOG_DEFAULT, "[%s] RX size=%u", (ivars->ifnum==0)?"pei":"aux", size);
}

void TetraPEISerialDriver::handleInterruptPacket(const uint8_t *packet, uint32_t size)
{

}
