import java.util.Properties

plugins { `java-library` }

java {
    sourceCompatibility = JavaVersion.VERSION_17
    targetCompatibility = JavaVersion.VERSION_17
}

val sdkDir: String = System.getenv("ANDROID_HOME") ?: Properties().apply {
    rootProject.file("local.properties").takeIf { it.exists() }?.inputStream()?.use { load(it) }
}.getProperty("sdk.dir") ?: error("Set ANDROID_HOME or sdk.dir")

dependencies {
    compileOnly(files("$sdkDir/platforms/android-36/android.jar"))
}
