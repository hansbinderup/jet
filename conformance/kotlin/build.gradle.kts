// Runs the conformance suite against the generated Kotlin runtime (dist/kotlin).
// Run it with npm run test:kotlin (see CONTRIBUTING.md).
plugins {
    kotlin("jvm") version "2.2.21"
    application
}

repositories { mavenCentral() }

layout.buildDirectory = file("../../build/conformance-kotlin")

kotlin {
    compilerOptions { allWarningsAsErrors = true }
    sourceSets.main { kotlin.setSrcDirs(listOf("../../dist/kotlin", "src")) }
}

application { mainClass = "RunnerKt" }

tasks.named<JavaExec>("run") { workingDir = file("../..") }
