// A tiny app that uses the built package from Kotlin and Java, run by CI to check it installs and
// works. It uses the oldest Kotlin the package supports. See test:packages in package.json.
plugins {
    kotlin("jvm") version "2.0.21"
    application
}

repositories {
    maven { url = uri("../../../dist/packages/kotlin/build/repo") }
    mavenCentral()
}

dependencies { implementation("io.github.hansbinderup:jet-lang-runtime:${property("jetVersion")}") }

layout.buildDirectory = file("../../../build/kotlin-example")

application { mainClass = "MainKt" }
