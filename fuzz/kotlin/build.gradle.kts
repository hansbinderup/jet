// Builds the Kotlin fuzz harness (fuzz/README.md). scripts/fuzz.sh kotlin runs install, which puts
// it and Jazzer in build/fuzz-kotlin/lib, and then starts Jazzer.
plugins { kotlin("jvm") version "2.2.21" }

repositories { mavenCentral() }

dependencies { implementation("com.code-intelligence:jazzer:0.30.0") }

layout.buildDirectory = file("../../build/fuzz-kotlin")

kotlin { sourceSets.main { kotlin.setSrcDirs(listOf("../../dist/kotlin", "src")) } }

tasks.register<Sync>("install") {
    from(tasks.jar, configurations.runtimeClasspath)
    into(layout.buildDirectory.dir("lib"))
}
