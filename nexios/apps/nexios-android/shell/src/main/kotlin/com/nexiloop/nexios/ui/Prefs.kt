package com.nexiloop.nexios.ui

import android.content.Context
import android.content.SharedPreferences
import androidx.compose.runtime.mutableStateMapOf
import androidx.compose.ui.graphics.Color
import com.nexiloop.nexios.NexiApp

/** Shell preferences, observable from Compose. Stored device-protected so they exist before first unlock. */
object Prefs {
    private val sp: SharedPreferences by lazy {
        NexiApp.instance.createDeviceProtectedStorageContext()
            .getSharedPreferences("nexi", Context.MODE_PRIVATE)
    }
    private val cache = mutableStateMapOf<String, Any?>()

    fun int(key: String, def: Int): Int = cache.getOrPut(key) { sp.getInt(key, def) } as Int
    fun bool(key: String, def: Boolean): Boolean = cache.getOrPut(key) { sp.getBoolean(key, def) } as Boolean
    fun string(key: String, def: String): String = cache.getOrPut(key) { sp.getString(key, def) } as String

    fun set(key: String, value: Int) { cache[key] = value; sp.edit().putInt(key, value).apply() }
    fun set(key: String, value: Boolean) { cache[key] = value; sp.edit().putBoolean(key, value).apply() }
    fun set(key: String, value: String) { cache[key] = value; sp.edit().putString(key, value).apply() }

    fun accent(): Color = AccentPresets[int("accent", 0).coerceIn(0, AccentPresets.lastIndex)]
}
