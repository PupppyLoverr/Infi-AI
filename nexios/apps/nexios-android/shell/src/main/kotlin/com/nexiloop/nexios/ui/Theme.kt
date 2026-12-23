package com.nexiloop.nexios.ui

import androidx.compose.animation.core.Spring
import androidx.compose.animation.core.spring
import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.Immutable
import androidx.compose.runtime.staticCompositionLocalOf
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.Font
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontVariation
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.em
import androidx.compose.ui.unit.sp
import com.nexiloop.nexios.R

@Immutable
data class NexiColors(
    val dark: Boolean,
    val bg: Color,
    val surface: Color,
    val surfaceHigh: Color,
    val glass: Color,
    val glassHigh: Color,
    val stroke: Color,
    val text: Color,
    val textDim: Color,
    val textFaint: Color,
    val accent: Color,
    val onAccent: Color,
    val danger: Color,
    val good: Color,
    val warn: Color,
)

val AccentPresets = listOf(
    0xFF2676FA, 0xFF7853ED, 0xFF008C86, 0xFFE34B32, 0xFFD28B11, 0xFFDE3274,
).map { Color(it) }

fun nexiColors(dark: Boolean, accent: Color) = if (dark) {
    NexiColors(
        dark = true,
        bg = Color(0xFF090A0C),
        surface = Color(0xFF1B1C20),
        surfaceHigh = Color(0xFF26272C),
        glass = Color(0x8C16181E),
        glassHigh = Color(0x29FFFFFF),
        stroke = Color(0x1FFFFFFF),
        text = Color(0xFFF5F6F8),
        textDim = Color(0xA8F5F6F8),
        textFaint = Color(0x8FF5F6F8),
        accent = accent,
        onAccent = Color.White,
        danger = Color(0xFFFF6259),
        good = Color(0xFF34D17A),
        warn = Color(0xFFF4B942),
    )
} else {
    NexiColors(
        dark = false,
        bg = Color(0xFFF3F4F8),
        surface = Color(0xFFFFFFFF),
        surfaceHigh = Color(0xFFF6F7FA),
        glass = Color(0xA6FFFFFF),
        glassHigh = Color(0x14000000),
        stroke = Color(0x14000000),
        text = Color(0xFF14161B),
        textDim = Color(0xA814161B),
        textFaint = Color(0x9314161B),
        accent = accent,
        onAccent = Color.White,
        danger = Color(0xFFD93B32),
        good = Color(0xFF1FA85C),
        warn = Color(0xFFB07A00),
    )
}

@OptIn(androidx.compose.ui.text.ExperimentalTextApi::class)
private fun inter(weight: Int) = Font(
    R.font.inter,
    weight = FontWeight(weight),
    variationSettings = FontVariation.Settings(FontVariation.weight(weight), FontVariation.Setting("opsz", 20f)),
)

val Arc = FontFamily(Font(R.font.nexi_arc))
private val sans = FontFamily(inter(290), inter(400), inter(460), inter(510), inter(560), inter(620), inter(700))
private val base = TextStyle(fontFamily = sans, fontFeatureSettings = "'cv05', 'cv10', 'cv11', 'cv13', 'ss01'")

@Immutable
data class NexiType(
    val display: TextStyle,
    val title: TextStyle,
    val headline: TextStyle,
    val body: TextStyle,
    val label: TextStyle,
    val caption: TextStyle,
)

private fun typography(weight: Int) = NexiType(
    display = base.copy(fontSize = 34.sp, fontWeight = FontWeight(560 + weight), letterSpacing = (-0.034).em, lineHeight = 41.sp),
    title = base.copy(fontSize = 22.sp, fontWeight = FontWeight(560 + weight), letterSpacing = (-0.022).em, lineHeight = 27.sp),
    headline = base.copy(fontSize = 17.sp, fontWeight = FontWeight(560 + weight), letterSpacing = (-0.017).em, lineHeight = 22.sp),
    body = base.copy(fontSize = 15.5.sp, fontWeight = FontWeight(460 + weight), letterSpacing = (-0.012).em, lineHeight = 21.sp),
    label = base.copy(fontSize = 13.sp, fontWeight = FontWeight(510 + weight), letterSpacing = (-0.008).em, lineHeight = 17.sp),
    caption = base.copy(fontSize = 12.sp, fontWeight = FontWeight(460 + weight), lineHeight = 15.sp),
)

private val styles = listOf(typography(-60), typography(0), typography(60))

val LocalColors = staticCompositionLocalOf { nexiColors(true, AccentPresets[0]) }

object Nexi {
    val colors: NexiColors
        @Composable get() = LocalColors.current
    val type get() = styles[Prefs.int("text_weight", 1).coerceIn(styles.indices)]
}

/** Interruptible springs: every system surface animates with these so motion can reverse mid-way. */
object Motion {
    fun <T> snappy() = spring<T>(dampingRatio = 0.86f, stiffness = 520f)
    fun <T> smooth() = spring<T>(dampingRatio = 0.9f, stiffness = 300f)
    fun <T> bouncy() = spring<T>(dampingRatio = 0.68f, stiffness = 380f)
    fun <T> gentle() = spring<T>(dampingRatio = Spring.DampingRatioNoBouncy, stiffness = 180f)
}

@Composable
fun NexiTheme(
    dark: Boolean = isSystemInDarkTheme(),
    accent: Color = Prefs.accent(),
    content: @Composable () -> Unit,
) {
    CompositionLocalProvider(LocalColors provides nexiColors(dark, accent), content = content)
}
