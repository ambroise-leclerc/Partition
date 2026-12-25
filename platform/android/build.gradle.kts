plugins {
    id("com.android.application") version "9.5.3" apply false
    id("com.android.library") version "9.5.3" apply false
}

// The sources of WebFront, at the revision of cmake/Dependencies.cmake: a checkout beside the project, or -PwebfrontDir=<path>.
extra["webfrontDir"] = file(providers.gradleProperty("webfrontDir").orNull ?: "../../../WebFront").also {
    if (!it.resolve("platform/android").isDirectory) throw GradleException("No WebFront in $it: clone https://github.com/BareNative/WebFront there, or pass -PwebfrontDir=<path>")
}.absoluteFile
