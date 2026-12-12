import java.io.File
import java.util.Base64

plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
}

android {
    namespace = "com.nomadclone.app"
    compileSdk = 35

    defaultConfig {
        applicationId = "com.nomadclone.app"
        minSdk = 26
        targetSdk = 35
        versionCode = 1
        versionName = "0.1.0"
        ndk {
            abiFilters += listOf("arm64-v8a", "x86_64")
        }
        externalNativeBuild {
            cmake {
                arguments += listOf("-DANDROID_STL=c++_shared")
                cppFlags += listOf("-std=c++17", "-O2")
            }
        }
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = "3.22.1"
        }
    }

    buildTypes {
        release {
            isMinifyEnabled = false
            // Signing via CI secrets (base64 keystore di-decode workflow); lokal tanpa env → unsigned.
            val storeB64 = System.getenv("NOMAD_KEYSTORE_B64")
            val storePass = System.getenv("NOMAD_KEYSTORE_PASS")
            if (storeB64 != null && storePass != null) {
                val ksFile = File(System.getProperty("java.io.tmpdir"), "nomad-release.keystore")
                if (!ksFile.exists()) {
                    val bytes = Base64.getDecoder().decode(storeB64)
                    ksFile.writeBytes(bytes)
                }
                signingConfigs {
                    create("ci") {
                        storeFile = ksFile
                        storePassword = storePass
                        keyAlias = "nomad"
                        keyPassword = storePass
                    }
                }
                signingConfig = signingConfigs.getByName("ci")
            }
        }
    }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    kotlinOptions {
        jvmTarget = "17"
    }
}

dependencies {
    implementation("com.squareup.okhttp3:okhttp:4.12.0")
    testImplementation("junit:junit:4.13.2")
    testImplementation("org.json:json:20240303")
}

