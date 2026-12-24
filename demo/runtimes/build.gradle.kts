// Builds the Kotlin examples in this folder against the generated runtime (dist/kotlin).
// demo/check-runtimes.mjs kotlin runs install and then each file's main().
plugins { kotlin("jvm") version "2.2.21" }

repositories { mavenCentral() }

layout.buildDirectory = file("../../build/runtimes-kotlin")

kotlin {
    compilerOptions { allWarningsAsErrors = true }
    sourceSets.main {
        kotlin.setSrcDirs(listOf(".", "../../dist/kotlin"))
        kotlin.exclude("*.kts")
    }
}

tasks.register<Sync>("install") {
    from(tasks.jar, configurations.runtimeClasspath)
    into(layout.buildDirectory.dir("lib"))
}
