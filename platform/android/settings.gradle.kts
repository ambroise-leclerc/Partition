// Partition for Android (docs/DEVELOPPEMENT.md):
//   gradle -p platform/android :app:assembleRelease
pluginManagement { repositories { google(); mavenCentral(); gradlePluginPortal() } }
dependencyResolutionManagement { repositories { google(); mavenCentral() } }
rootProject.name = "Partition"
include(":app", ":webfront")
