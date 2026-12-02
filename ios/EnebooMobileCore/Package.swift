// swift-tools-version: 5.9
import PackageDescription

let package = Package(
    name: "EnebooMobileCore",
    platforms: [
        .iOS(.v16),
        .macOS(.v13)
    ],
    products: [
        .library(name: "EnebooMobileCore", targets: ["EnebooMobileCore"])
    ],
    targets: [
        .target(name: "EnebooMobileCore"),
        .testTarget(name: "EnebooMobileCoreTests", dependencies: ["EnebooMobileCore"])
    ]
)
