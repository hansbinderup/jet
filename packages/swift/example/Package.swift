// swift-tools-version:5.9
// A tiny app that uses the package from this repository, as an app that depends on its URL would.
// See test:packages in package.json.
import PackageDescription

let package = Package(
    name: "jet-example",
    platforms: [.macOS(.v10_15)],
    dependencies: [.package(name: "jet", path: "../../..")],
    targets: [.executableTarget(name: "jet-example", dependencies: [.product(name: "Jet", package: "jet")], path: "Sources")]
)
