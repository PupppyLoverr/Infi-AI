plugins {
    id("org.jetbrains.kotlin.jvm")
    application
}

kotlin { jvmToolchain(17) }

application { mainClass.set("com.nexiloop.linkd.MainKt") }

dependencies {
    implementation(project(":link"))
    implementation("org.json:json:20240303")
    implementation("com.google.zxing:core:3.5.3")
}
