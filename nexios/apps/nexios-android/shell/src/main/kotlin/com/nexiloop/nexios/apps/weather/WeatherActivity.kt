package com.nexiloop.nexios.apps.weather

import android.net.Uri
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.nexiloop.nexios.R
import com.nexiloop.nexios.apps.settings.Field
import com.nexiloop.nexios.ui.*
import kotlinx.coroutines.*
import org.json.JSONObject
import java.net.URL
import java.time.LocalDate
import java.time.LocalDateTime
import java.time.format.DateTimeFormatter
import javax.net.ssl.HttpsURLConnection
import kotlin.math.roundToInt

private fun getJson(url: String): JSONObject {
    val conn = URL(url).openConnection() as HttpsURLConnection
    conn.connectTimeout = 8000
    conn.readTimeout = 8000
    return try { conn.inputStream.bufferedReader().use { JSONObject(it.readText()) } }
    finally { conn.disconnect() }
}

private fun condition(code: Int) = when (code) {
    0 -> "Clear"
    1, 2 -> "Partly cloudy"
    3 -> "Overcast"
    45, 48 -> "Fog"
    in 51..57 -> "Drizzle"
    in 71..77, 85, 86 -> "Snow"
    in 95..99 -> "Thunderstorms"
    else -> "Rain"
}

private fun symbol(code: Int) = when (code) {
    0, 1 -> Icons.Sun
    in 95..99 -> Icons.Bolt
    else -> Icons.Cloud
}

private fun Double.degrees() = "${roundToInt()}°"
private val glass get() = if (com.nexiloop.nexios.ui.GlassStyle.on) Color(0x670D2643) else com.nexiloop.nexios.ui.GlassStyle.Solid

fun currentTemperature(now: Long): String {
    val age = now / 3600000 - Prefs.int("weather_hour", 0)
    return if (age in 0..3) Prefs.string("weather_temp", "") else ""
}

class WeatherActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent { NexiTheme(dark = true) { Weather() } }
    }

    @Composable
    private fun Weather() {
        val saved = remember { getPreferences(MODE_PRIVATE) }
        var city by remember { mutableStateOf(saved.getString("city", null)?.let(::JSONObject)) }
        var data by remember { mutableStateOf(saved.getString("forecast", null)?.let(::JSONObject)) }
        var search by remember { mutableStateOf(city == null) }
        var query by remember { mutableStateOf("") }
        var results by remember { mutableStateOf(listOf<JSONObject>()) }
        var status by remember { mutableStateOf("") }
        var refresh by remember { mutableIntStateOf(0) }
        if (search && city != null) androidx.activity.compose.BackHandler { search = false }
        LaunchedEffect(query, search) {
            if (!search) return@LaunchedEffect
            results = emptyList()
            status = ""
            if (query.trim().length < 2) return@LaunchedEffect
            delay(450)
            status = "Searching…"
            try {
                val found = withContext(Dispatchers.IO) {
                    getJson("https://geocoding-api.open-meteo.com/v1/search?name=${Uri.encode(query.trim())}&count=6")
                        .optJSONArray("results")
                }
                results = if (found == null) emptyList() else List(found.length()) { found.getJSONObject(it) }
                status = if (results.isEmpty()) "No matching cities" else ""
            } catch (e: CancellationException) { throw e }
            catch (_: Exception) { status = "Couldn’t look up cities. Check your connection." }
        }
        LaunchedEffect(city, refresh, search) {
            val location = city ?: return@LaunchedEffect
            if (search) return@LaunchedEffect
            status = "Updating…"
            try {
                val response = withContext(Dispatchers.IO) {
                    getJson("https://api.open-meteo.com/v1/forecast?latitude=${location.getDouble("latitude")}" +
                        "&longitude=${location.getDouble("longitude")}&timezone=auto&current=temperature_2m,weather_code" +
                        "&hourly=temperature_2m,weather_code&daily=weather_code,temperature_2m_max,temperature_2m_min")
                }
                val temp = response.getJSONObject("current").getDouble("temperature_2m").degrees()
                response.getJSONObject("daily")
                response.getJSONObject("hourly")
                saved.edit().putString("city", location.toString()).putString("forecast", response.toString()).apply()
                Prefs.set("weather_temp", temp)
                Prefs.set("weather_hour", (System.currentTimeMillis() / 3600000).toInt())
                data = response
                status = ""
            } catch (e: CancellationException) { throw e }
            catch (_: Exception) { status = if (data != null) "Offline · showing saved forecast" else "Forecast unavailable. Tap refresh to retry." }
        }
        Box(Modifier.fillMaxSize(), contentAlignment = Alignment.TopCenter) {
            Image(painterResource(R.drawable.wall_peak), null, Modifier.fillMaxSize(), contentScale = ContentScale.Crop)
            Box(Modifier.fillMaxSize().background(Brush.verticalGradient(listOf(Color(0x590E213A), Color(0xA40B263E)))))
            Column(Modifier.widthIn(max = 590.dp).fillMaxSize().systemBarsPadding().imePadding()
                .verticalScroll(rememberScrollState()).padding(20.dp), horizontalAlignment = Alignment.CenterHorizontally,
                verticalArrangement = Arrangement.spacedBy(14.dp)) {
                Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                    RoundButton(if (search) Icons.ChevronLeft else Icons.Plus, glass, Color.White, 46.dp) {
                        if (search && city == null) finish() else search = !search
                    }
                    Box(Modifier.weight(1f), Alignment.Center) {
                        T(if (search) "Choose a city" else city?.optString("name").orEmpty(), Nexi.type.title, maxLines = 1)
                    }
                    if (!search) RoundButton(Icons.Refresh, glass, Color.White, 46.dp) { refresh++ }
                    else Spacer(Modifier.width(46.dp))
                }
                if (search) {
                    Field(query, { query = it.take(100) }, "Search for a city", fill = glass)
                    T("City searches go to Open-Meteo. No GPS access needed.", Nexi.type.label, Color.White)
                    results.forEach { result ->
                        Row(Modifier.fillMaxWidth().clip(Squircle(22.dp)).background(glass).pressable {
                            if (city?.optInt("id") != result.optInt("id")) data = null
                            city = result
                            search = false
                            query = ""
                        }.padding(18.dp), verticalAlignment = Alignment.CenterVertically) {
                            Icon(Icons.Location, Color.White, 20.dp)
                            T(listOf("name", "admin1", "country").map { result.optString(it) }
                                .filter(String::isNotBlank).distinct().joinToString(", "), modifier = Modifier.padding(start = 12.dp))
                        }
                    }
                } else data?.let { Forecast(it) }
                if (status.isNotEmpty()) T(status, Nexi.type.label)
                T("Weather data by Open-Meteo · GeoNames", Nexi.type.caption, Color.White,
                    Modifier.clip(CircleShape).background(glass).padding(horizontal = 16.dp, vertical = 9.dp))
            }
        }
    }
}

@Composable
private fun Forecast(data: JSONObject) {
    val daily = data.getJSONObject("daily")
    val hourly = data.getJSONObject("hourly")
    val current = data.getJSONObject("current")
    val now = LocalDateTime.parse(current.getString("time"))
    val temp = current.getDouble("temperature_2m").degrees()
    T(temp, Nexi.type.display.copy(fontSize = 98.sp, lineHeight = 106.sp, fontWeight = FontWeight(400)))
    T(condition(current.getInt("weather_code")) + "  ·  " + now.format(DateTimeFormatter.ofPattern("EEE HH:mm")), Nexi.type.headline)
    Spacer(Modifier.height(48.dp))
    Row(Modifier.fillMaxWidth().clip(Squircle(28.dp)).background(glass).padding(vertical = 20.dp)) {
        for (i in now.hour until now.hour + 5) {
            Column(Modifier.weight(1f), horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.spacedBy(11.dp)) {
                T(if (i == now.hour) "Now" else "%02d:00".format(i % 24), Nexi.type.label)
                Icon(symbol(hourly.getJSONArray("weather_code").getInt(i)), Color.White, 23.dp)
                T(hourly.getJSONArray("temperature_2m").getDouble(i).degrees(), Nexi.type.headline)
            }
        }
    }
    Column(Modifier.fillMaxWidth().clip(Squircle(28.dp)).background(glass).padding(horizontal = 20.dp, vertical = 10.dp)) {
        for (i in 0 until daily.getJSONArray("time").length()) {
            val day = LocalDate.parse(daily.getJSONArray("time").getString(i))
            Row(Modifier.fillMaxWidth().height(48.dp), verticalAlignment = Alignment.CenterVertically) {
                T(if (i == 0) "Today" else day.format(DateTimeFormatter.ofPattern("EEEE")), modifier = Modifier.weight(1f))
                Icon(symbol(daily.getJSONArray("weather_code").getInt(i)), Color.White, 20.dp)
                val hi = daily.getJSONArray("temperature_2m_max").getDouble(i).degrees()
                val lo = daily.getJSONArray("temperature_2m_min").getDouble(i).degrees()
                T("$hi  /  $lo", modifier = Modifier.padding(start = 25.dp))
            }
        }
    }
}
