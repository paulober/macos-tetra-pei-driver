//
//  ContentView.swift
//  MotorolaTetraPeiApp
//
//  Created by Paul Oberosler on 22.11.25.
//

import SwiftUI

struct ContentView: View {
    var body: some View {
        VStack {
            Image(systemName: "globe")
                .imageScale(.large)
                .foregroundStyle(.tint)
            Text("This utility installs a driver for the Motorola TETRA PEI on you Mac in the background. (This software is not related to Motorola)")
        }
        .padding()
    }
}

#Preview {
    ContentView()
}
