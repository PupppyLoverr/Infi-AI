plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.plugin.compose")
}

android {
    namespace = "com.nexiloop.nexios"
    compileSdk = 36

    defaultConfig {
        applicationId = "com.nexiloop.nexios"
        minSdk = 36
        targetSdk = 36
        versionCode = 2
        versionName = "0.2.0"
    }

    signingConfigs {
        // AOSP platform test key, fetched by scripts/fetch-platform-key.sh (not committed).
        create("platform") {
            storeFile = rootProject.file("keys/platform.p12")
            storePassword = "android"
            keyAlias = "platform"
            keyPassword = "android"
            storeType = "pkcs12"
        }
    }

    buildTypes {
        debug { signingConfig = signingConfigs.getByName("platform") }
        release {
            signingConfig = signingConfigs.getByName("platform")
            isMinifyEnabled = true
            isShrinkResources = true
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"), "proguard-rules.pro")
        }
    }

    buildFeatures { compose = true }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    lint { checkReleaseBuilds = false }
}

dependencies {
    implementation(platform("androidx.compose:compose-bom:2025.12.00"))
    implementation("androidx.compose.ui:ui")
    implementation("androidx.compose.foundation:foundation")
    implementation("androidx.compose.animation:animation")
    implementation("androidx.activity:activity-compose:1.11.0")
    for (artifact in listOf("camera-camera2", "camera-lifecycle", "camera-video", "camera-view")) {
        implementation("androidx.camera:$artifact:1.5.2")
    }
    implementation("androidx.lifecycle:lifecycle-runtime-compose:2.9.4")
    implementation("androidx.savedstate:savedstate")
    implementation(project(":link"))
    implementation("com.google.zxing:core:3.5.3")
    compileOnly(project(":hidden-stubs"))
    testImplementation("junit:junit:4.13.2")
}
