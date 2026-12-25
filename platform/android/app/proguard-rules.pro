# The native library finds these by name (MainAndroid.cpp, MidiAndroid.cpp).
-keep class org.partition.app.Pianos { *; }
-keep class org.partition.app.PartitionActivity { native <methods>; }
