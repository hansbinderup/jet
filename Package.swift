// swift-tools-version:5.9
// The Swift package of Jet (docs/languages/swift.md). Swift packages are installed from a repository's
// root, so this file is here, and the generated runtime in packages/swift/Sources is committed.
import PackageDescription

let package = Package(
    name: "jet",
    platforms: [.iOS(.v13), .macOS(.v10_15), .tvOS(.v13), .watchOS(.v6), .visionOS(.v1)],
    products: [.library(name: "Jet", targets: ["Jet"])],
    targets: [.target(name: "Jet", path: "packages/swift/Sources/Jet")]
)
