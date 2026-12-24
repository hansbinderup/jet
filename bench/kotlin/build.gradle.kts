// Benchmarks the Kotlin runtime (dist/kotlin/Jet.kt) on bench/cases; see bench/README.md.
// Run it with bench/run.sh. Pass -PjetRuntime=path/to/Jet.kt to measure another copy of the
// runtime, and -PbuildTo=dir to build somewhere else.
plugins { kotlin("jvm") version "2.2.21" }

repositories { mavenCentral() }

layout.buildDirectory = file(findProperty("buildTo") ?: "../../build/bench-kotlin")

kotlin {
    sourceSets.main { kotlin.setSrcDirs(listOf("src")) }
}

tasks.compileKotlin { source(findProperty("jetRuntime") ?: file("../../dist/kotlin/Jet.kt")) }

tasks.register<Sync>("install") {
    from(tasks.jar, configurations.runtimeClasspath)
    into(layout.buildDirectory.dir("lib"))
}
