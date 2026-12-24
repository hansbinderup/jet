# Jet for Swift

`Sources/Jet` is the source of the Swift package that [`Package.swift`](../../Package.swift)
in the root of this repository describes. Swift packages are installed straight
from a repository, so unlike the other runtimes these generated files are
committed. Don't edit them: change [`langs/swift`](../../langs/swift) and run
`npm run generate:swift`. CI checks that they are up to date.

How to use the package is in the [Swift guide](../../docs/languages/swift.md).
