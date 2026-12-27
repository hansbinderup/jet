// The Kotlin runner for fuzz/compare/compare.py, which builds it.
plugins {
    kotlin("jvm") version "2.2.21"
    application
}

repositories { mavenCentral() }

layout.buildDirectory = file("../../../build/fuzz-compare/kotlin")

kotlin { sourceSets.main { kotlin.setSrcDirs(listOf("../../../dist/kotlin", "kotlin")) } }

application { mainClass = "CompareKt" }
