//
//  AppDelegate.swift
//  MotorolaTPG2200
//
//  Created by Paul Oberosler on 22.11.25.
//

import Cocoa
import SystemExtensions

class AppDelegate: NSObject, NSApplicationDelegate, OSSystemExtensionRequestDelegate {
    let driverID = "dev.paulober.MotorolaTetraPeiDriver"
    
    func applicationDidFinishLaunching(_ notification: Notification) {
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
