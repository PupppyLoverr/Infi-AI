package com.nexiloop.nexios.apps.weather

import android.net.Uri
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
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

fun condition(code: Int) = when (code) {
    0 -> "Clear"
    1, 2 -> "Partly cloudy"
    3 -> "Overcast"
    45, 48 -> "Fog"
    in 51..57 -> "Drizzle"
    in 71..77, 85, 86 -> "Snow"
    in 95..99 -> "Thunderstorms"
    else -> "Rain"
}

fun symbol(code: Int) = when (code) {
    0, 1 -> Icons.Sun
    in 95..99 -> Icons.Bolt
    else -> Icons.Cloud
}

private fun Double.degrees() = "${roundToInt()}°"
private fun Modifier.pane(corner: androidx.compose.ui.unit.Dp): Modifier {
    val shape = androidx.compose.foundation.shape.RoundedCornerShape(corner)
    return clip(shape).background(glass).then(if (!com.nexiloop.nexios.ui.GlassStyle.on) Modifier else
        Modifier.border(.8.dp, Brush.linearGradient(listOf(Color.White.copy(.45f), Color.White.copy(.08f), Color.White.copy(.24f))), shape))
}
private val glass get() = if (com.nexiloop.nexios.ui.GlassStyle.on) Color(0x4D12304D) else com.nexiloop.nexios.ui.GlassStyle.Solid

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
                        "&longitude=${location.getDouble("longitude")}&timezone=auto&current=temperature_2m,weather_code,wind_speed_10m" +
                        "&hourly=temperature_2m,weather_code&daily=weather_code,temperature_2m_max,temperature_2m_min,uv_index_max")
                }
                val temp = response.getJSONObject("current").getDouble("temperature_2m").degrees()
                response.getJSONObject("daily")
                response.getJSONObject("hourly")
                saved.edit().putString("city", location.toString()).putString("forecast", response.toString()).apply()
                Prefs.set("weather_temp", temp)
                val today = response.getJSONObject("daily")
                Prefs.set("weather_city", location.optString("name"))
                Prefs.set("weather_code", response.getJSONObject("current").getInt("weather_code"))
                Prefs.set("weather_range", "H ${today.getJSONArray("temperature_2m_max").getDouble(0).degrees()}  L ${today.getJSONArray("temperature_2m_min").getDouble(0).degrees()}")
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
    val highs = daily.getJSONArray("temperature_2m_max")
    val lows = daily.getJSONArray("temperature_2m_min")
    val days = daily.getJSONArray("time").length()
    T("High ${highs.getDouble(0).degrees()}   Low ${lows.getDouble(0).degrees()}", Nexi.type.body)
    Spacer(Modifier.height(26.dp))
    Row(Modifier.fillMaxWidth().pane(28.dp).padding(vertical = 18.dp, horizontal = 6.dp)) {
        for (i in now.hour until now.hour + 6) {
            Column(Modifier.weight(1f), horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.spacedBy(10.dp)) {
                T(if (i == now.hour) "Now" else "%02d".format(i % 24), Nexi.type.label)
                Icon(symbol(hourly.getJSONArray("weather_code").getInt(i)), Color.White, 22.dp)
                T(hourly.getJSONArray("temperature_2m").getDouble(i).degrees(), Nexi.type.headline)
            }
        }
    }
    val coldest = (0 until days).minOf { lows.getDouble(it) }
    val span = ((0 until days).maxOf { highs.getDouble(it) } - coldest).coerceAtLeast(1.0)
    Column(Modifier.fillMaxWidth().pane(28.dp).padding(horizontal = 18.dp, vertical = 8.dp)) {
        for (i in 0 until days) {
            val day = LocalDate.parse(daily.getJSONArray("time").getString(i))
            Row(Modifier.fillMaxWidth().height(46.dp), verticalAlignment = Alignment.CenterVertically) {
                T(if (i == 0) "Today" else day.format(DateTimeFormatter.ofPattern("EEEE")), modifier = Modifier.width(108.dp), maxLines = 1)
                Icon(symbol(daily.getJSONArray("weather_code").getInt(i)), Color.White, 20.dp)
                T(lows.getDouble(i).degrees(), Nexi.type.body, Color.White.copy(.75f), Modifier.width(48.dp), align = androidx.compose.ui.text.style.TextAlign.End)
                androidx.compose.foundation.Canvas(Modifier.weight(1f).padding(horizontal = 12.dp).height(5.dp)) {
                    val round = androidx.compose.ui.geometry.CornerRadius(size.height / 2)
                    drawRoundRect(Color.White.copy(.2f), cornerRadius = round)
                    val from = ((lows.getDouble(i) - coldest) / span * size.width).toFloat()
                    val to = ((highs.getDouble(i) - coldest) / span * size.width).toFloat()
                    drawRoundRect(Brush.horizontalGradient(listOf(Color(0xFF7ED3C4), Color(0xFFF6C65B)), 0f, size.width),
                        androidx.compose.ui.geometry.Offset(from, 0f), androidx.compose.ui.geometry.Size((to - from).coerceAtLeast(size.height), size.height), round)
                }
                T(highs.getDouble(i).degrees(), Nexi.type.body, modifier = Modifier.width(36.dp), align = androidx.compose.ui.text.style.TextAlign.End)
            }
        }
    }
    val wind = current.optDouble("wind_speed_10m")
    val uv = daily.optJSONArray("uv_index_max")?.optDouble(0) ?: Double.NaN
    if (!wind.isNaN() && !uv.isNaN()) Row(Modifier.fillMaxWidth(), Arrangement.spacedBy(12.dp)) {
        val level = when { uv < 3 -> "Low"; uv < 6 -> "Moderate"; uv < 8 -> "High"; uv < 11 -> "Very high"; else -> "Extreme" }
        listOf(Triple(Icons.Navigation, "Wind", "${wind.roundToInt()} km/h"), Triple(Icons.Sun, "UV index", "${uv.roundToInt()} $level")).forEach { (icon, name, value) ->
            Column(Modifier.weight(1f).pane(24.dp).padding(16.dp)) {
                Row(verticalAlignment = Alignment.CenterVertically) { Icon(icon, Color.White, 15.dp); T(name, Nexi.type.label, modifier = Modifier.padding(start = 6.dp)) }
                T(value, Nexi.type.title, modifier = Modifier.padding(top = 6.dp), maxLines = 1)
            }
        }
    }
}
