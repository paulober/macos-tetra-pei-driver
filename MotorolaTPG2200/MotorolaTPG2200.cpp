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

#include "MotorolaTPG2200.h"

/* init
 *
 * Initializes the object by allocating memory for its instance variables.
 */
bool MotorolaTPG2200::init()
{
    if (!super::init()) {
        return false;
    }
    
exit:
    return true;
}

/* free
 *
 * Releases the memory for the object's instance variables.
 */
void MotorolaTPG2200::free()
{
    super::free();
}

kern_return_t
IMPL(MotorolaTPG2200, Start)
{
    kern_return_t ret;
    
    ret = Start(provider, SUPERDISPATCH);
    if (ret != kIOReturnSuccess) {
        Stop(provider, SUPERDISPATCH);
        return ret;
    }
    
    os_log(OS_LOG_DEFAULT, "TPG2200USB: Start");
    
    RegisterService();
    
    return ret;
}

kern_return_t
IMPL(MotorolaTPG2200, HwActivate)
{
    os_log(OS_LOG_DEFAULT, "TPG2200USB: HwActivate");
    // TODO: cast provider to IOUSBHostInterface, discover/open bulk pipes, start RX
    return super::HwActivate();
}

kern_return_t
IMPL(MotorolaTPG2200, HwDeactivate)
{
    os_log(OS_LOG_DEFAULT, "TPG2200USB: HwDeactivate");
    // TODO: cancel I/O, close pipes, clear members
    return super::HwDeactivate();
}
