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

import Cocoa
import SystemExtensions

class AppDelegate: NSObject, NSApplicationDelegate, OSSystemExtensionRequestDelegate {
    let driverID = "dev.paulober.TetraPEISerialDriver"
    
    func applicationDidFinishLaunching(_ notification: Notification) {
        let deactivationRequest = OSSystemExtensionRequest.deactivationRequest(forExtensionWithIdentifier: driverID, queue: .main)
        OSSystemExtensionManager.shared.submitRequest(deactivationRequest)
        
        Swift.print("Waiting 5s for deactivation request to complete...")
        // wait 5s
        RunLoop.main.run(until: Date().addingTimeInterval(5))
        Swift.print("Continuing with activation...")
        
        let request = OSSystemExtensionRequest.activationRequest(forExtensionWithIdentifier: driverID, queue: DispatchQueue.main)
        request.delegate = self
        let extensionManager = OSSystemExtensionManager.shared
        extensionManager.submitRequest(request)
    }
    
    func request(_ request: OSSystemExtensionRequest, didFinishWithResult result: OSSystemExtensionRequest.Result) {
        Swift.print("Request finished successfully")
    }
    
    func request(_ request: OSSystemExtensionRequest, didFailWithError error: any Error) {
        Swift.print("Request failed. \(error)")
    }
    
    func requestNeedsUserApproval(_ request: OSSystemExtensionRequest) {
        Swift.print("Request needs approval.")
    }
    
    func request(_ request: OSSystemExtensionRequest, actionForReplacingExtension existing: OSSystemExtensionProperties, withExtension ext: OSSystemExtensionProperties) -> OSSystemExtensionRequest.ReplacementAction {
        Swift.print("Request needs to replace the extension")
        
        return .replace
    }
}
