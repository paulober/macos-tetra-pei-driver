//
//  MotorolaTPG2200.cpp
//  MotorolaTPG2200
//
//  Created by Paul Oberosler on 21.11.25.
//

#include <os/log.h>
#include <DriverKit/IOUserServer.h>
#include <DriverKit/IOLib.h>
#include <DriverKit/OSCollections.h>
#include <USBSerialDriverKit/USBSerialDriverKit.h>
#include <USBDriverKit/USBDriverKit.h>

#include "MotorolaTPG2200.h"

// IVars-Definition
struct MotorolaTPG2200_IVars {
    IOUSBHostInterface* interface = nullptr;
    IOUSBHostPipe*      bulkIn    = nullptr;
    IOUSBHostPipe*      bulkOut   = nullptr;
};

#define _interface  ivars->interface
#define _bulkIn     ivars->bulkIn
#define _bulkOut    ivars->bulkOut

/* init
 *
 * Initializes the object by allocating memory for its instance variables.
 */
bool MotorolaTPG2200::init()
{
    if (!super::init()) {
        return false;
    }
    
    ivars = IONewZero(MotorolaTPG2200_IVars, 1);
    if (!ivars) {
        return false;
    }
    
    return true;
}

/* free
 *
 * Releases the memory for the object's instance variables.
 */
void MotorolaTPG2200::free()
{
    // resources have been cleared in HwDeactivate and stop
    IOSafeDeleteNULL(ivars, MotorolaTPG2200_IVars, 1);
    super::free();
}

kern_return_t
IMPL(MotorolaTPG2200, Start)
{
    kern_return_t ret;
    bool status = false;
    
    os_log(OS_LOG_DEFAULT, "TPG2200USB: Start");

    // Call super's Start
    ret = super::Start(provider, SUPERDISPATCH);
    if (ret != kIOReturnSuccess) {
        goto exit;
    }

    // remember provider as IOUSBHostInterface (for HwActivate)
    _interface = OSDynamicCast(IOUSBHostInterface, provider);
    if (_interface == nullptr) {
        os_log(OS_LOG_DEFAULT, "TPG2200USB: Provider is not IOUSBHostInterface");
        ret = kIOReturnUnsupported;
        goto fail;
    }

    // Register MotorolaTPG2200 as an available service.
    ret = RegisterService();
    if (ret != kIOReturnSuccess)
        goto fail;
    
    status = true;
    
fail:
    if (status == false)
        Stop_Impl(provider);
    
exit:
    // TODO: maybe more debug print
    return ret;
}

kern_return_t
IMPL(MotorolaTPG2200, Stop)
{
    _interface = nullptr;
    
    super::Stop(provider, SUPERDISPATCH);
    return kIOReturnSuccess;
}

kern_return_t
IMPL(MotorolaTPG2200, HwActivate)
{
    kern_return_t ret = kIOReturnSuccess;
    bool status = false;
    const IOUSBConfigurationDescriptor* cfgDesc = nullptr;
    const IOUSBInterfaceDescriptor* ifDesc = nullptr;
    const IOUSBEndpointDescriptor* epDesc = nullptr;
    const IOUSBDescriptorHeader* current = nullptr;
    
    // TODO: if this is after the first goto i get error cannot jump but why?
    int16_t bulkInAddr = -1;
    int16_t bulkOutAddr = -1;
    
    os_log(OS_LOG_DEFAULT, "TPG2200USB: HwActivate");

    if (_interface == nullptr) {
        os_log(OS_LOG_DEFAULT, "TPG2200USB: No USB interface saved from Start()");
        return kIOReturnNoDevice;
    }
    
    ret = super::HwActivate();
    if (ret != kIOReturnSuccess)
        goto fail;

    ret = _interface->Open(this, 0, nullptr);
    if (ret != kIOReturnSuccess) {
        os_log(OS_LOG_DEFAULT, "TPG2200USB: Open interface failed: 0x%x", ret);
        return ret;
    }
    
    // get bEndpointAddress fields from IOUSBEndpointDescriptor structures for in and out
    cfgDesc = _interface->CopyConfigurationDescriptor();
    if (!cfgDesc) {
        // or invalid or no media
        ret = kIOReturnIOError;
        goto fail;
    }
    
    ifDesc = _interface->GetInterfaceDescriptor(cfgDesc);
    if (!ifDesc) {
        ret = kIOReturnIOError;
        goto fail;
    }
    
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
        
        os_log(OS_LOG_DEFAULT, "bulk ep: addr=0x%02x, dir=%s",
               epAddr, epDir == kIOUSBEndpointDirectionIn ? "In" : "Out");
    }
    
    if (bulkInAddr == -1 || bulkOutAddr == -1) {
        ret = kIOReturnInvalid;
        goto fail;
    }
        
    // open pipes
    ret = _interface->CopyPipe((uint8_t)bulkOutAddr, &_bulkOut);
    if (ret != kIOReturnSuccess || !_bulkOut) {
        // TODO: maybe set ret in case success but nullptr
        os_log(OS_LOG_DEFAULT, "Cannot copy bulkOut pipe from interface!");
        goto fail;
    }
    
    ret = _interface->CopyPipe((uint8_t)bulkInAddr, &_bulkIn);
    if (ret != kIOReturnSuccess || !_bulkIn) {
        os_log(OS_LOG_DEFAULT, "Cannot copy bulkIn pipe from interface");
        goto fail;
    }
    
    status = true;
    
fail:
    if (cfgDesc) {
        IOFree((void*)cfgDesc, cfgDesc->wTotalLength);
        cfgDesc = nullptr;
    }
    
    if (!status) {
        OSObjectSafeReleaseNULL(_bulkIn);
        OSObjectSafeReleaseNULL(_bulkOut);
        
        if (_interface)
            _interface->Close(this, 0);
    }
    
    return ret;
}

kern_return_t
IMPL(MotorolaTPG2200, HwDeactivate)
{
    os_log(OS_LOG_DEFAULT, "TPG2200USB: HwDeactivate");
    
    if (_bulkIn) {
        // TODO: ignore ret?, what for second arg - maybe hey if it fails to abort no problem just return success because we don't care e.g.
        _bulkIn->Abort(0, kIOReturnAborted, this);
        // bad - also done by legacy OSSafeReleaseNULL
        //_bulkIn->release();
        // legacy
        //OSSafeReleaseNULL()
        // new
        //OSObjectRelease()
        //OSObjectSafeReleaseNULL()
        OSObjectSafeReleaseNULL(_bulkIn);
    }
    if (_bulkOut) {
        _bulkOut->Abort(0, kIOReturnAborted, this);
        OSObjectSafeReleaseNULL(_bulkOut);
    }
    
    // close interface
    if (_interface) {
        // TODO: what to do with return value of kern_return_t here?
        _interface->Close(this, 0);
    }

    return super::HwDeactivate();
}

// HINWEIS:
// IMPL(MotorolaTPG2200, HwProgramFlowControl) hier NICHT definieren,
// solange die Methode nicht in der .iig mit der exakten Signatur deklariert ist.
// Für dein Gerät genügt später eine No-Op-Implementierung mit kIOReturnSuccess.
