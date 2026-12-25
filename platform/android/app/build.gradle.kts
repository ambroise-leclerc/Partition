plugins { id("com.android.application") }

val webfront = rootProject.extra["webfrontDir"] as File
val resources = layout.buildDirectory.dir("partition").get().asFile      // CMake packs the scores, the catalogue and the music fonts there

android {
    namespace = "org.partition.app"
    compileSdk = 35
    ndkVersion = "30.0.14904198"
    defaultConfig {
        applicationId = "org.partition.app"
        minSdk = 28
        targetSdk = 35
        versionCode = 1
        versionName = "0.1.0"
        ndk { abiFilters += (providers.gradleProperty("abis").orNull ?: "arm64-v8a,x86_64").split(",") }
        externalNativeBuild {
            cmake {
                arguments += listOf("-DANDROID_STL=c++_shared", "-DPARTITION_WEBFRONT_DIR=$webfront", "-DPARTITION_ANDROID_RESOURCES=$resources")
                targets += "partition"
            }
        }
    }
    externalNativeBuild {
        cmake {
            path = file("../../../CMakeLists.txt")
            version = "3.31.6"
        }
    }
    sourceSets.getByName("main").assets.srcDir(resources)
    buildTypes {
        release {
            isMinifyEnabled = true
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"), "proguard-rules.pro")
            signingConfig = signingConfigs.getByName("debug")       // good enough to install it by hand; a store needs a key of its own
        }
    }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}

// The archive exists once CMake ran.
for (variant in listOf("Debug", "Release"))
    tasks.matching { it.name == "merge${variant}Assets" }.configureEach { dependsOn("externalNativeBuild$variant") }

dependencies { implementation(project(":webfront")) }
