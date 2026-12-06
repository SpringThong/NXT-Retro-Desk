// SPDX-License-Identifier: GPL-3.0-only — NXT Retro Desk Android companion v1.0
plugins { id("com.android.application"); id("org.jetbrains.kotlin.android") }
val nxtKeystore = System.getenv("NXT_DESK_KEYSTORE_FILE")
android {
    namespace = "vn.nguyenxuanthong.nxtdesk"
    compileSdk = 34
    defaultConfig {
        applicationId = "vn.nguyenxuanthong.nxtdesk"
        minSdk = 26
        targetSdk = 34
        versionCode = 20901
        versionName = "2.1-test1"
    }
    if(!nxtKeystore.isNullOrBlank()) signingConfigs.create("nxtRelease") {
        storeFile = file(nxtKeystore)
        storePassword = System.getenv("NXT_DESK_KEYSTORE_PASSWORD")
        keyAlias = System.getenv("NXT_DESK_KEY_ALIAS")
        keyPassword = System.getenv("NXT_DESK_KEY_PASSWORD")
    }
    buildTypes { release {
        isMinifyEnabled = false
        signingConfig = signingConfigs.getByName(if(nxtKeystore.isNullOrBlank()) "debug" else "nxtRelease")
    } }
    compileOptions { sourceCompatibility = JavaVersion.VERSION_17; targetCompatibility = JavaVersion.VERSION_17 }
    kotlinOptions { jvmTarget = "17" }
}

dependencies {
    testImplementation("org.json:json:20240303")
    testImplementation("junit:junit:4.13.2") }
