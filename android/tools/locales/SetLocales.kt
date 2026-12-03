/*
 * Copyright 2026 Marek Wesołowski
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
// WSA-Next © 2026 Marek Wesołowski - wesmar
//
// Sets Android's system language list the way Settings > System > Languages does
// (LocalePicker.updateLocales), for collect-play-apps.ps1: Google Play delivers an app's
// language splits for every language on the device's list, so a reference installation that
// lists them all collects the apps with every language. The first language stays the UI's.
//
// Reflection only: this tool does not need android.jar. Build with build.ps1, which compiles
// this source and packages the Kotlin runtime into DEX for app_process.
// Usage:
//   adb push out/classes.dex /data/local/tmp/locales.dex
//   adb shell CLASSPATH=/data/local/tmp/locales.dex app_process /system/bin SetLocales "pl-PL,en-US,de,..."
// It needs root (adb root) and prints the list Android now uses.
object SetLocales {
    @JvmStatic
    fun main(args: Array<String>) {
        if (args.size != 1) {
            System.err.println("usage: SetLocales <comma-separated BCP 47 language tags>")
            kotlin.system.exitProcess(2)
        }

        try {
            val configurationClass = Class.forName("android.content.res.Configuration")
            val localeListClass = Class.forName("android.os.LocaleList")
            val service = Class.forName("android.app.ActivityManager")
                .getMethod("getService")
                .invoke(null)
            val config = service.javaClass.getMethod("getConfiguration").invoke(service)
            val list = localeListClass.getMethod("forLanguageTags", String::class.java)
                .invoke(null, args[0])

            configurationClass.getMethod("setLocales", localeListClass).invoke(config, list)
            configurationClass.getField("userSetLocale").setBoolean(config, true)
            service.javaClass.getMethod(
                "updatePersistentConfigurationWithAttribution",
                configurationClass,
                String::class.java,
                String::class.java
            ).invoke(service, config, "com.android.shell", null)

            val now = service.javaClass.getMethod("getConfiguration").invoke(service)
            println(configurationClass.getMethod("getLocales").invoke(now))
        } catch (error: ReflectiveOperationException) {
            System.err.println("Unable to update Android locales: $error")
            throw error
        }
    }
}
