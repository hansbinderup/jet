// swift-tools-version:5.9
// Runs the conformance suite against the Swift package in this repository; see main.swift.
import PackageDescription

let package = Package(
    name: "jet-conformance",
    platforms: [.macOS(.v13), .iOS(.v16)],
    dependencies: [.package(name: "jet", path: "../..")],
    targets: [.executableTarget(name: "run-swift", dependencies: [.product(name: "Jet", package: "jet")], path: "Sources")]
)
