// The Maven Central package io.github.hansbinderup:jet-lang-runtime. generator/package.py copies this
// folder, puts the generated Jet.kt and JetBytecode.kt in src/, and runs gradle build publish, which
// writes a Maven repository to build/repo; see CONTRIBUTING.md, "Releasing".
import org.jetbrains.kotlin.gradle.dsl.JvmTarget
import org.jetbrains.kotlin.gradle.dsl.KotlinVersion

plugins {
    kotlin("jvm") version "2.2.21"
    id("ru.vyarus.animalsniffer") version "2.0.1"
    `maven-publish`
    signing
}

group = "io.github.hansbinderup"
version = "0.7.0" // x-release-please-version
description = "Jet runtime for Kotlin, Java and Android: load and evaluate readable, CEL-like rules written in JSON."

repositories { mavenCentral() }

dependencies {
    // Fails the build if the runtime uses something Android 5 (API 21) doesn't have.
    signature("com.toasttab.android:gummy-bears-api-21:0.17.0@signature")
}

kotlin {
    explicitApi()
    coreLibrariesVersion = "2.0.21"
    compilerOptions {
        // Java 8 bytecode that apps on Kotlin 2.0 and newer can use.
        languageVersion = KotlinVersion.KOTLIN_2_0
        apiVersion = KotlinVersion.KOTLIN_2_0
        jvmTarget = JvmTarget.JVM_1_8
        freeCompilerArgs.add("-Xjdk-release=1.8")
        allWarningsAsErrors = true
    }
    sourceSets.main { kotlin.setSrcDirs(listOf("src")) }
}

java {
    sourceCompatibility = JavaVersion.VERSION_1_8
    targetCompatibility = JavaVersion.VERSION_1_8
    withSourcesJar()
    withJavadocJar()
}

tasks.withType<Jar>().configureEach {
    isPreserveFileTimestamps = false
    isReproducibleFileOrder = true
    from("LICENSE") { into("META-INF") }
}
tasks.jar { manifest { attributes("Automatic-Module-Name" to "io.github.hansbinderup.jet") } }
// Maven Central wants a javadoc jar; the docs are in the sources and on the site.
tasks.named<Jar>("javadocJar") { from("README.md") }

publishing {
    repositories { maven { url = uri(layout.buildDirectory.dir("repo")) } }
    publications.create<MavenPublication>("maven") {
        from(components["java"])
        pom {
            name = "Jet"
            description = project.description
            url = "https://hansbinderup.github.io/jet/"
            licenses { license { name = "MIT"; url = "https://opensource.org/license/mit" } }
            developers { developer { id = "hansbinderup"; name = "Hans Binderup" } }
            scm {
                url = "https://github.com/hansbinderup/jet"
                connection = "scm:git:https://github.com/hansbinderup/jet.git"
            }
        }
    }
}

// Maven Central only takes signed files. The release workflow passes the key in SIGNING_KEY.
signing {
    val key = System.getenv("SIGNING_KEY")
    isRequired = false
    if (!key.isNullOrEmpty()) {
        useInMemoryPgpKeys(key, System.getenv("SIGNING_PASSWORD") ?: "")
        sign(publishing.publications)
    }
}
