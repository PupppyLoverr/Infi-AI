package com.nexiloop.nexios.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.size
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.StrokeJoin
import androidx.compose.ui.graphics.drawscope.Fill
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.drawscope.scale
import androidx.compose.ui.graphics.vector.PathParser
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp

/** NexiOS line icons, drawn on a 24 unit grid. [fill] parts are solid, [d] parts are stroked. */
class NexiIcon(val d: String, val fill: String = "")

object Icons {
    val Wifi = NexiIcon("M2.5 9.5a14 14 0 0 1 19 0 M5.8 13a9.2 9.2 0 0 1 12.4 0 M9 16.4a4.6 4.6 0 0 1 6 0", "M12 18.6a1.2 1.2 0 1 0 0 2.4 1.2 1.2 0 0 0 0-2.4z")
    val Bluetooth = NexiIcon("M7 7.5l10 9-5 4.5V3l5 4.5-10 9")
    val Cell = NexiIcon("M4.5 20v-3 M9.5 20v-7 M14.5 20V9 M19.5 20V4")
    val Data = NexiIcon("M8 20V5 M4 9l4-4 4 4 M16 4v15 M12 15l4 4 4-4")
    val Airplane = NexiIcon("", "M21 15.5v-1.8l-7.7-4.9V4a1.3 1.3 0 0 0-2.6 0v4.8L3 13.7v1.8l7.7-2.3v4.3l-2 1.5V20.5l3.3-.9 3.3.9V19l-2-1.5v-4.3z")
    val Torch = NexiIcon("M8 2.5h8V6l-2 3.2V20a2 2 0 0 1-4 0V9.2L8 6z M8 6h8 M12 12.5v2.5")
    val Moon = NexiIcon("M20 14.6A8.6 8.6 0 1 1 9.4 4a7 7 0 0 0 10.6 10.6z")
    val Sun = NexiIcon("M12 8a4 4 0 1 0 0 8 4 4 0 0 0 0-8z M12 2v2 M12 20v2 M4.9 4.9l1.4 1.4 M17.7 17.7l1.4 1.4 M2 12h2 M20 12h2 M4.9 19.1l1.4-1.4 M17.7 6.3l1.4-1.4")
    val Volume = NexiIcon("M4 9.5v5h3.5L12.5 19V5L7.5 9.5z M16.2 8.8a4.6 4.6 0 0 1 0 6.4 M18.8 6.2a8.3 8.3 0 0 1 0 11.6")
    val Mute = NexiIcon("M4 9.5v5h3.5L12.5 19V5L7.5 9.5z M16.5 9.5l5 5 M21.5 9.5l-5 5")
    val Vibrate = NexiIcon("M8.5 4h7a1.5 1.5 0 0 1 1.5 1.5v13a1.5 1.5 0 0 1-1.5 1.5h-7A1.5 1.5 0 0 1 7 18.5v-13A1.5 1.5 0 0 1 8.5 4z M3.5 9v6 M20.5 9v6")
    val Rotate = NexiIcon("M4 12a8 8 0 0 1 13.7-5.7L20 8.5 M20 4v4.5h-4.5 M20 12a8 8 0 0 1-13.7 5.7L4 15.5 M4 20v-4.5h4.5")
    val Location = NexiIcon("M12 21.5s7-6 7-11.7a7 7 0 1 0-14 0c0 5.700 7 11.7 7 11.7z M12 7.300a2.500 2.500 0 1 0 0 5 2.500 2.500 0 0 0 0-5z")
    val Hotspot = NexiIcon("M7.800 17.200a6 6 0 1 1 8.400 0 M5 20a10 10 0 1 1 14 0", "M12 11a2 2 0 1 0 0 4 2 2 0 0 0 0-4z")
    val Battery = NexiIcon("M5 7h12a2 2 0 0 1 2 2v6a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V9a2 2 0 0 1 2-2z M22 10.500v3")
    val Leaf = NexiIcon("M5 19C5 10 10 5 20 4c0 10-5 15-13 15 M5 19c2-5 5-8 9-10")
    val Contrast = NexiIcon("M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18z", "M12 3a9 9 0 0 1 0 18z")
    val Screenshot = NexiIcon("M4 8V6a2 2 0 0 1 2-2h2 M16 4h2a2 2 0 0 1 2 2v2 M20 16v2a2 2 0 0 1-2 2h-2 M8 20H6a2 2 0 0 1-2-2v-2 M9 12a3 3 0 1 0 6 0 3 3 0 0 0-6 0z")
    val Record = NexiIcon("M12 4a8 8 0 1 0 0 16 8 8 0 0 0 0-16z", "M12 8.500a3.500 3.500 0 1 0 0 7 3.500 3.500 0 0 0 0-7z")
    val Settings = NexiIcon("M12 6a6 6 0 1 0 0 12 6 6 0 0 0 0-12z M12 9.800a2.200 2.200 0 1 0 0 4.400 2.200 2.200 0 0 0 0-4.400z M12 2.500V6 M12 18v3.500 M2.500 12H6 M18 12h3.500 M5.300 5.300l2.500 2.500 M16.200 16.200l2.500 2.500 M5.300 18.700l2.500-2.500 M16.200 7.800l2.500-2.500")
    val Search = NexiIcon("M10.500 4a6.500 6.500 0 1 0 0 13 6.500 6.500 0 0 0 0-13z M15.500 15.500L20 20")
    val Plus = NexiIcon("M12 5v14 M5 12h14")
    val Minus = NexiIcon("M5 12h14")
    val Close = NexiIcon("M6 6l12 12 M18 6L6 18")
    val Check = NexiIcon("M5 12.500l4.500 4.500L19 7")
    val ChevronRight = NexiIcon("M9 5l7 7-7 7")
    val ChevronLeft = NexiIcon("M15 5l-7 7 7 7")
    val ChevronDown = NexiIcon("M5 9l7 7 7-7")
    val ChevronUp = NexiIcon("M5 15l7-7 7 7")
    val Play = NexiIcon("", "M8 5.200v13.600a.800.800 0 0 0 1.200.700l11-6.800a.800.800 0 0 0 0-1.400l-11-6.800A.800.800 0 0 0 8 5.200z")
    val Pause = NexiIcon("", "M7 5h3.200v14H7z M13.800 5H17v14h-3.200z")
    val Next = NexiIcon("M19 5v14", "M5 5.600v12.800a.700.700 0 0 0 1.100.600l9.400-6.400a.700.700 0 0 0 0-1.200L6.100 5a.700.700 0 0 0-1.100.600z")
    val Prev = NexiIcon("M5 5v14", "M19 5.600v12.800a.700.700 0 0 1-1.100.600l-9.400-6.400a.700.700 0 0 1 0-1.200L17.900 5a.700.700 0 0 1 1.100.600z")
    val Phone = NexiIcon("M6.500 3.500h3l1.500 4-2 1.500a12 12 0 0 0 6 6l1.500-2 4 1.500v3a2 2 0 0 1-2 2A15.500 15.500 0 0 1 4.500 5.500a2 2 0 0 1 2-2z")
    val Message = NexiIcon("M5 5h14a2 2 0 0 1 2 2v9a2 2 0 0 1-2 2h-7l-5 3.500V18H5a2 2 0 0 1-2-2V7a2 2 0 0 1 2-2z")
    val Camera = NexiIcon("M4 8h3l1.500-2.500h7L17 8h3a1.500 1.500 0 0 1 1.500 1.500v8.500A1.500 1.500 0 0 1 20 19.500H4A1.500 1.500 0 0 1 2.500 18V9.500A1.500 1.500 0 0 1 4 8z M12 10.500a3.300 3.300 0 1 0 0 6.600 3.300 3.300 0 0 0 0-6.600z")
    val Image = NexiIcon("M5 4h14a2 2 0 0 1 2 2v12a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V6a2 2 0 0 1 2-2z M3.500 16.500l5-5 4.500 4.500 2.500-2.500 5 5 M15.500 8a1.300 1.300 0 1 0 0 2.600 1.300 1.300 0 0 0 0-2.600z")
    val Folder = NexiIcon("M3 7a2 2 0 0 1 2-2h4l2 2.500h8a2 2 0 0 1 2 2V17a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z")
    val File = NexiIcon("M7 3h7l5 5v11a2 2 0 0 1-2 2H7a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2z M14 3v5h5")
    val Note = NexiIcon("M6 3.500h12a2 2 0 0 1 2 2v13a2 2 0 0 1-2 2H6a2 2 0 0 1-2-2v-13a2 2 0 0 1 2-2z M8 8.500h8 M8 12h8 M8 15.500h5")
    val Clock = NexiIcon("M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18z M12 7.500V12l3 2")
    val Timer = NexiIcon("M12 6a7.500 7.500 0 1 0 0 15 7.500 7.500 0 0 0 0-15z M12 9.500v4 M9.500 2.500h5")
    val Alarm = NexiIcon("M12 6a7 7 0 1 0 0 14 7 7 0 0 0 0-14z M12 9.500V13l2.500 1.500 M4 5.500L6.500 3 M20 5.500L17.500 3")
    val Calculator = NexiIcon("M7 3h10a2 2 0 0 1 2 2v14a2 2 0 0 1-2 2H7a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2z M8.500 7h7v3h-7z M8.500 14h.010 M12 14h.010 M15.500 14h.010 M8.500 17.500h.010 M12 17.500h.010 M15.500 17.500h.010")
    val Globe = NexiIcon("M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18z M3 12h18 M12 3c2.800 2.500 4 5.500 4 9s-1.200 6.500-4 9c-2.800-2.500-4-5.500-4-9s1.200-6.500 4-9z")
    val User = NexiIcon("M12 4a4 4 0 1 0 0 8 4 4 0 0 0 0-8z M4.500 20.500a7.500 7.500 0 0 1 15 0")
    val Lock = NexiIcon("M6.500 10.500h11a1.500 1.500 0 0 1 1.500 1.500v7a1.500 1.500 0 0 1-1.500 1.500h-11A1.500 1.500 0 0 1 5 19v-7a1.500 1.500 0 0 1 1.500-1.500z M8 10.500V7.500a4 4 0 0 1 8 0v3")
    val LockFill = NexiIcon("M8.500 11V7.500a3.500 3.500 0 0 1 7 0V11", "M6.500 10h11a2 2 0 0 1 2 2v6.500a2 2 0 0 1-2 2h-11a2 2 0 0 1-2-2V12a2 2 0 0 1 2-2z")
    val Unlock = NexiIcon("M6.500 10.500h11a1.500 1.500 0 0 1 1.500 1.500v7a1.500 1.500 0 0 1-1.500 1.500h-11A1.500 1.500 0 0 1 5 19v-7a1.500 1.500 0 0 1 1.500-1.500z M8 10.500V7.500a4 4 0 0 1 7.500-2")
    val Bell = NexiIcon("M6 16.500V11a6 6 0 0 1 12 0v5.500l1.500 2h-15z M10 20.500a2 2 0 0 0 4 0")
    val Edit = NexiIcon("M4 20l1-4.500L16.500 4l3.500 3.500L8.500 19z M14 6.500l3.500 3.500")
    val Trash = NexiIcon("M4.500 6.500h15 M9 6.500V4h6v2.500 M6.500 6.500l1 13a1.500 1.500 0 0 0 1.500 1.500h6a1.500 1.500 0 0 0 1.500-1.500l1-13")
    val Share = NexiIcon("M12 15V3.500 M8 7.500l4-4 4 4 M5 12v6.500A1.500 1.500 0 0 0 6.500 20h11a1.500 1.500 0 0 0 1.500-1.500V12")
    val Link = NexiIcon("M10 14a4 4 0 0 0 5.700 0l3-3a4 4 0 0 0-5.700-5.700L12 6.300 M14 10a4 4 0 0 0-5.700 0l-3 3a4 4 0 0 0 5.700 5.700l1-1")
    val Laptop = NexiIcon("M5.500 5h13A1.500 1.500 0 0 1 20 6.500V15H4V6.500A1.500 1.500 0 0 1 5.500 5z M2 18.500h20")
    val Tablet = NexiIcon("M5 3.500h14a1.500 1.500 0 0 1 1.500 1.500v14a1.500 1.500 0 0 1-1.500 1.500H5A1.500 1.500 0 0 1 3.500 19V5A1.500 1.500 0 0 1 5 3.500z M10.500 17.500h3")
    val Device = NexiIcon("M8.500 2.500h7A1.500 1.500 0 0 1 17 4v16a1.500 1.500 0 0 1-1.500 1.500h-7A1.500 1.500 0 0 1 7 20V4a1.500 1.500 0 0 1 1.500-1.500z M10.500 18.500h3")
    val Cast = NexiIcon("M3 8V6.500A1.500 1.500 0 0 1 4.500 5h15A1.500 1.500 0 0 1 21 6.500v11a1.500 1.500 0 0 1-1.500 1.500H14 M3 12a7 7 0 0 1 7 7 M3 15.500a3.500 3.500 0 0 1 3.500 3.500", "M3 18.200a.800.800 0 1 0 0 1.600.800.800 0 0 0 0-1.600z")
    val Mic = NexiIcon("M12 3a3 3 0 0 0-3 3v5.500a3 3 0 0 0 6 0V6a3 3 0 0 0-3-3z M5.500 11.500a6.500 6.500 0 0 0 13 0 M12 18v3")
    val Keyboard = NexiIcon("M4 6h16a1.500 1.500 0 0 1 1.500 1.500v9A1.500 1.500 0 0 1 20 18H4a1.500 1.500 0 0 1-1.500-1.500v-9A1.500 1.500 0 0 1 4 6z M6.500 10h.010 M10 10h.010 M14 10h.010 M17.500 10h.010 M8 14.500h8")
    val Home = NexiIcon("M4 11l8-7 8 7v8a1.500 1.500 0 0 1-1.500 1.500h-13A1.500 1.500 0 0 1 4 19z M9.500 20.500V14h5v6.500")
    val Grid = NexiIcon("M4.500 4.500h6v6h-6z M13.500 4.500h6v6h-6z M4.500 13.500h6v6h-6z M13.500 13.500h6v6h-6z")
    val Star = NexiIcon("M12 3.500l2.600 5.300 5.900.900-4.300 4.100 1 5.800L12 16.800l-5.200 2.800 1-5.800-4.300-4.100 5.900-.900z")
    val Heart = NexiIcon("M12 20s-7.500-4.600-7.500-10.200A4.300 4.300 0 0 1 12 7a4.300 4.300 0 0 1 7.500 2.800C19.500 15.400 12 20 12 20z")
    val Download = NexiIcon("M12 4v11.500 M8 11.500l4 4 4-4 M5 20h14")
    val Upload = NexiIcon("M12 15.500V4 M8 8l4-4 4 4 M5 20h14")
    val Info = NexiIcon("M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18z M12 11v5.500 M12 7.500h.010")
    val Shield = NexiIcon("M12 3l7.500 2.800v5.700c0 4.500-3 8-7.500 9.500-4.500-1.500-7.500-5-7.500-9.500V5.800z M9 12l2.200 2.200L15.200 10")
    val Eye = NexiIcon("M2.500 12S6 5.500 12 5.500 21.500 12 21.500 12 18 18.500 12 18.500 2.500 12 2.500 12z M12 9a3 3 0 1 0 0 6 3 3 0 0 0 0-6z")
    val Palette = NexiIcon("M12 3a9 9 0 0 0 0 18c1.400 0 2-1 2-2 0-1.500-1-1.500-1-3s1-2 2.500-2H18a3 3 0 0 0 3-3c0-4.500-4-8-9-8z M7.500 12h.010 M9.500 7.800h.010 M14.500 7.500h.010")
    val Cpu = NexiIcon("M7 5h10a2 2 0 0 1 2 2v10a2 2 0 0 1-2 2H7a2 2 0 0 1-2-2V7a2 2 0 0 1 2-2z M9.500 9.500h5v5h-5z M9 2.500V5 M15 2.500V5 M9 19v2.500 M15 19v2.500 M2.500 9H5 M2.500 15H5 M19 9h2.500 M19 15h2.500")
    val Storage = NexiIcon("M5 4.500h14a1.500 1.500 0 0 1 1.500 1.500v3A1.500 1.500 0 0 1 19 10.500H5A1.500 1.500 0 0 1 3.500 9V6A1.500 1.500 0 0 1 5 4.500z M5 13.500h14a1.500 1.500 0 0 1 1.500 1.500v3a1.500 1.500 0 0 1-1.500 1.500H5A1.500 1.500 0 0 1 3.500 18v-3A1.500 1.500 0 0 1 5 13.500z M7 7.500h.010 M7 16.500h.010")
    val Sparkle = NexiIcon("M11 3.500l1.800 5.200a2 2 0 0 0 1.300 1.300l5.200 1.800-5.200 1.800a2 2 0 0 0-1.300 1.300L11 20.100l-1.800-5.200a2 2 0 0 0-1.300-1.300l-5.200-1.800 5.200-1.800a2 2 0 0 0 1.300-1.300z M18.500 3v4 M16.500 5h4")
    val Send = NexiIcon("M20.500 3.500L10 14 M20.500 3.500l-6.500 17-4-6.500-6.500-4z")
    val Copy = NexiIcon("M9.500 8h9A1.500 1.500 0 0 1 20 9.500v9a1.500 1.500 0 0 1-1.500 1.500h-9A1.500 1.500 0 0 1 8 18.500v-9A1.500 1.500 0 0 1 9.500 8z M5 16H4.500A1.500 1.500 0 0 1 3 14.500v-9A1.500 1.500 0 0 1 4.500 4h9A1.500 1.500 0 0 1 15 5.500V6")
    val Qr = NexiIcon("M4 4h6v6H4z M14 4h6v6h-6z M4 14h6v6H4z M14 14h2.500v2.500H14z M17.500 17.500H20V20h-2.500z M20 14v.010 M14 20v.010")
    val Power = NexiIcon("M12 3v9 M6.500 6.500a8 8 0 1 0 11 0")
    val More = NexiIcon("", "M5 10.500a1.500 1.500 0 1 0 0 3 1.500 1.500 0 0 0 0-3z M12 10.500a1.500 1.500 0 1 0 0 3 1.500 1.500 0 0 0 0-3z M19 10.500a1.500 1.500 0 1 0 0 3 1.500 1.500 0 0 0 0-3z")
    val Calendar = NexiIcon("M5 5.500h14a1.500 1.500 0 0 1 1.500 1.500v12a1.500 1.500 0 0 1-1.500 1.500H5A1.500 1.500 0 0 1 3.500 19V7A1.500 1.500 0 0 1 5 5.500z M3.500 10h17 M8 3v4 M16 3v4")
    val Cloud = NexiIcon("M7 18.500a4.500 4.500 0 0 1-.500-9A6 6 0 0 1 18 11a3.800 3.800 0 0 1-.500 7.500z")
    val Navigation = NexiIcon("M12 3l7.500 17.500L12 17l-7.500 3.500z")
    val Music = NexiIcon("M9 18V6l10-2v12 M6.500 15.500a2.500 2.500 0 1 0 0 5 2.500 2.500 0 0 0 0-5z M16.500 13.500a2.500 2.500 0 1 0 0 5 2.500 2.500 0 0 0 0-5z")
    val Headphones = NexiIcon("M4 15v-3a8 8 0 0 1 16 0v3 M4 14.500h2.500v5.500H5.500A1.500 1.500 0 0 1 4 18.500z M20 14.500h-2.500v5.500h1A1.500 1.500 0 0 0 20 18.500z")
    val Video = NexiIcon("M4.500 6h10A1.500 1.500 0 0 1 16 7.500v9a1.500 1.500 0 0 1-1.500 1.500h-10A1.500 1.500 0 0 1 3 16.500v-9A1.500 1.500 0 0 1 4.500 6z M16 10.500l5-3v9l-5-3")
    val Layers = NexiIcon("M12 3.500l9 5-9 5-9-5z M3.500 13l8.500 4.800 8.500-4.800 M3.500 17l8.500 4.800 8.500-4.800")
    val Split = NexiIcon("M5 4h14a1.500 1.500 0 0 1 1.500 1.500v13A1.500 1.500 0 0 1 19 20H5a1.500 1.500 0 0 1-1.500-1.500v-13A1.500 1.500 0 0 1 5 4z M12 4v16")
    val Pin = NexiIcon("M9 3.500h6l-1 6 3.500 3.500h-11L10 9.500z M12 13v7.500")
    val Bolt = NexiIcon("", "M13.500 2.500L5 13.500h5.500l-1 8 8.500-11h-5.500z")
    val Nfc = NexiIcon("M5 4h14a1.500 1.500 0 0 1 1.500 1.500v13A1.500 1.500 0 0 1 19 20H5a1.500 1.500 0 0 1-1.500-1.500v-13A1.500 1.500 0 0 1 5 4z M8 16V8l8 8V8")
    val Accessibility = NexiIcon("M12 3a1.800 1.800 0 1 0 0 3.600 1.800 1.800 0 0 0 0-3.600z M4.500 8.500l5 1.500h5l5-1.500 M9.500 10v4L7.500 20.500 M14.500 10v4l2 6.500 M9.500 14h5")
    val Apps = NexiIcon("", "M5 3.500a1.500 1.500 0 1 0 0 3 1.500 1.500 0 0 0 0-3z M12 3.500a1.500 1.500 0 1 0 0 3 1.500 1.500 0 0 0 0-3z M19 3.500a1.500 1.500 0 1 0 0 3 1.500 1.500 0 0 0 0-3z M5 10.500a1.500 1.500 0 1 0 0 3 1.500 1.500 0 0 0 0-3z M12 10.500a1.500 1.500 0 1 0 0 3 1.500 1.500 0 0 0 0-3z M19 10.500a1.500 1.500 0 1 0 0 3 1.500 1.500 0 0 0 0-3z M5 17.500a1.500 1.500 0 1 0 0 3 1.500 1.500 0 0 0 0-3z M12 17.500a1.500 1.500 0 1 0 0 3 1.500 1.500 0 0 0 0-3z M19 17.500a1.500 1.500 0 1 0 0 3 1.500 1.500 0 0 0 0-3z")
    val Backspace = NexiIcon("M8.500 5h11A1.500 1.500 0 0 1 21 6.500v11a1.500 1.500 0 0 1-1.500 1.500h-11L3 12z M11.500 9.500l5 5 M16.500 9.500l-5 5")
    val Refresh = NexiIcon("M20 12a8 8 0 1 1-2.300-5.700L20 8.500 M20 4v4.500h-4.500")
    val Window = NexiIcon("M4.500 5h15A1.500 1.500 0 0 1 21 6.500v11a1.500 1.500 0 0 1-1.500 1.500h-15A1.500 1.500 0 0 1 3 17.500v-11A1.500 1.500 0 0 1 4.500 5z M3 9h18")
    val Text = NexiIcon("M5 6.500V5h14v1.500 M12 5v14 M9 19h6")
    val Shuffle = NexiIcon("M3.500 7h3.200a4 4 0 0 1 3.300 1.800l4 6.400a4 4 0 0 0 3.300 1.800H20.500 M18 14.500l2.500 2.500-2.500 2.500 M3.500 17h3.200a4 4 0 0 0 3.300-1.800l.400-.600 M13.600 9.400l.400-.600A4 4 0 0 1 17.300 7H20.500 M18 4.500l2.500 2.500L18 9.500")
    val Repeat = NexiIcon("M17 3.500l3 3-3 3 M20 6.500H8a4 4 0 0 0-4 4v1 M7 20.500l-3-3 3-3 M4 17.500h12a4 4 0 0 0 4-4v-1")
    val Queue = NexiIcon("M4 6.500h16 M4 11.500h10 M4 16.500h7 M16 14v6l5-3z")
    val Stopwatch = NexiIcon("M12 6.500a7 7 0 1 0 0 14 7 7 0 0 0 0-14z M12 13.500l3-3 M10 3h4 M12 3v3.500")
}

private class Parsed(val stroke: Path?, val fill: Path?)

private val cache = HashMap<NexiIcon, Parsed>()

private fun parse(icon: NexiIcon): Parsed = cache.getOrPut(icon) {
    Parsed(
        icon.d.takeIf { it.isNotEmpty() }?.let { PathParser().parsePathString(it).toPath() },
        icon.fill.takeIf { it.isNotEmpty() }?.let { PathParser().parsePathString(it).toPath() },
    )
}

@Composable
fun Icon(icon: NexiIcon, tint: Color, size: Dp = 22.dp, modifier: Modifier = Modifier, weight: Float = 1.8f) {
    val parsed = remember(icon) { parse(icon) }
    Canvas(modifier.size(size)) {
        val s = this.size.minDimension / 24f
        scale(s, s, pivot = androidx.compose.ui.geometry.Offset.Zero) {
            parsed.fill?.let { drawPath(it, tint, style = Fill) }
            parsed.stroke?.let {
                drawPath(it, tint, style = Stroke(width = weight, cap = StrokeCap.Round, join = StrokeJoin.Round))
            }
        }
    }
}
