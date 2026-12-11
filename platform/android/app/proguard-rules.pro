# SDL calls the methods of the Java classes of the package by name (JNI), and the release build does not
# shrink (minifyEnabled false). The rules stay for a build that turns it on.
-keep class org.libsdl.app.** { *; }
-keep class org.tron2.android.** { *; }
