// The Java side of WebFront, compiled from its sources: the headers and these classes are then of the same revision.
plugins { id("com.android.library") }

val webfront = rootProject.extra["webfrontDir"] as File

android {
    namespace = "org.webfront.android"
    compileSdk = 35
    defaultConfig {
        minSdk = 28
        val version = Regex("""version\s*=\s*"([^"]+)"""").find(webfront.resolve("include/webfront/WebFront.hpp").readText())!!.groupValues[1]
        buildConfigField("String", "WEBFRONT_VERSION", "\"$version\"")
        consumerProguardFiles(webfront.resolve("platform/android/webfront/consumer-rules.pro"))
    }
    buildFeatures { buildConfig = true }
    sourceSets.getByName("main").java.srcDir(webfront.resolve("platform/android/webfront/src/main/java"))
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}

dependencies { api("androidx.webkit:webkit:1.18.0") }
