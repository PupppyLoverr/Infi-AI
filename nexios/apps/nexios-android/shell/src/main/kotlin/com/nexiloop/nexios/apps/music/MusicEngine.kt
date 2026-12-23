package com.nexiloop.nexios.apps.music

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.BroadcastReceiver
import android.content.ContentUris
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.pm.ServiceInfo
import android.database.ContentObserver
import android.graphics.Bitmap
import android.media.AudioAttributes
import android.media.AudioFocusRequest
import android.media.AudioManager
import android.media.MediaMetadata
import android.media.MediaPlayer
import android.media.session.MediaSession
import android.media.session.PlaybackState
import android.net.Uri
import android.os.Handler
import android.os.IBinder
import android.os.Looper
import android.os.PowerManager
import android.provider.MediaStore
import android.util.Log
import android.util.Size
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateMapOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.nexiloop.nexios.NexiApp
import com.nexiloop.nexios.R
import com.nexiloop.nexios.ui.Prefs
import java.util.concurrent.Executors

data class Track(
    val id: Long,
    val title: String,
    val artist: String,
    val album: String,
    val albumId: Long,
    val duration: Long,
    val uri: Uri,
    val number: Int = 0,
)

/** The NexiOS music player: library from the device's media store, queue, playback and the system media session. */
object Music {
    private const val TAG = "NexiMusic"
    const val CHANNEL = "music"
    const val NOTIF_ID = 4100

    var tracks by mutableStateOf<List<Track>>(emptyList()); private set
    var loaded by mutableStateOf(false); private set
    var queue by mutableStateOf<List<Track>>(emptyList()); private set
    var index by mutableIntStateOf(-1); private set
    var playing by mutableStateOf(false); private set
    var shuffle by mutableStateOf(false); private set
    /** 0 off, 1 whole queue, 2 current track. */
    var repeat by mutableIntStateOf(0); private set
    val current: Track? get() = queue.getOrNull(index)

    /** Album art by album id; an entry with a null value means the album has none. */
    val art = mutableStateMapOf<Long, Bitmap?>()

    private val ctx: Context get() = NexiApp.instance
    private val main = Handler(Looper.getMainLooper())
    private val io = Executors.newSingleThreadExecutor()
    private var player: MediaPlayer? = null
    private var prepared = false
    private var pendingSeek = 0L
    private var ordered: List<Track> = emptyList()
    private var session: MediaSession? = null
    private var started = false
    private var resumeOnFocus = false
    private var noisyRegistered = false

    private val audio by lazy { ctx.getSystemService(AudioManager::class.java) }
    private val attrs = AudioAttributes.Builder()
        .setUsage(AudioAttributes.USAGE_MEDIA).setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build()
    private val focus by lazy {
        AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN).setAudioAttributes(attrs)
            .setOnAudioFocusChangeListener({ change ->
                when (change) {
                    AudioManager.AUDIOFOCUS_LOSS -> { resumeOnFocus = false; pause() }
                    AudioManager.AUDIOFOCUS_LOSS_TRANSIENT -> { val was = playing; pause(); resumeOnFocus = was }
                    AudioManager.AUDIOFOCUS_GAIN -> if (resumeOnFocus) { resumeOnFocus = false; play() }
                }
            }, main).build()
    }
    private val noisy = object : BroadcastReceiver() {
        override fun onReceive(c: Context, i: Intent) = pause()
    }

    /** Idempotent. Safe before the audio permission is granted; call [scan] again once it is. */
    fun start() {
        if (started) return
        started = true
        ctx.getSystemService(NotificationManager::class.java).createNotificationChannel(
            NotificationChannel(CHANNEL, "Playback", NotificationManager.IMPORTANCE_LOW).apply { setShowBadge(false) },
        )
        ctx.contentResolver.registerContentObserver(
            MediaStore.Audio.Media.EXTERNAL_CONTENT_URI, true,
            object : ContentObserver(main) {
                override fun onChange(selfChange: Boolean) { main.removeCallbacks(rescan); main.postDelayed(rescan, 800) }
            },
        )
        shuffle = Prefs.bool("music.shuffle", false)
        repeat = Prefs.int("music.repeat", 0)
        scan()
    }

    private val rescan = Runnable { scan() }

    fun scan() {
        io.execute {
            val found = ArrayList<Track>()
            try {
                ctx.contentResolver.query(
                    MediaStore.Audio.Media.EXTERNAL_CONTENT_URI,
                    arrayOf(
                        MediaStore.Audio.Media._ID, MediaStore.Audio.Media.TITLE, MediaStore.Audio.Media.ARTIST,
                        MediaStore.Audio.Media.ALBUM, MediaStore.Audio.Media.ALBUM_ID, MediaStore.Audio.Media.DURATION,
                        MediaStore.Audio.Media.CD_TRACK_NUMBER,
                    ),
                    "${MediaStore.Audio.Media.IS_MUSIC} != 0 OR ${MediaStore.Audio.Media.IS_PODCAST} != 0 OR ${MediaStore.Audio.Media.IS_AUDIOBOOK} != 0",
                    null, "${MediaStore.Audio.Media.TITLE} COLLATE NOCASE",
                )?.use { c ->
                    while (c.moveToNext()) {
                        val id = c.getLong(0)
                        found += Track(
                            id, c.getString(1) ?: "Unknown",
                            c.getString(2)?.takeUnless { it == "<unknown>" } ?: "Unknown artist",
                            c.getString(3)?.takeUnless { it == "<unknown>" } ?: "Unknown album",
                            c.getLong(4), c.getLong(5),
                            ContentUris.withAppendedId(MediaStore.Audio.Media.EXTERNAL_CONTENT_URI, id),
                            c.getString(6)?.substringBefore('/')?.trim()?.toIntOrNull() ?: 0,
                        )
                    }
                }
            } catch (e: SecurityException) {
                Log.w(TAG, "library not readable yet: $e")
            }
            main.post {
                tracks = found
                val first = !loaded
                loaded = true
                if (first) restoreQueue() else pruneQueue()
            }
        }
    }

    private fun restoreQueue() {
        val ids = Prefs.string("music.queue", "").split(',').mapNotNull { it.toLongOrNull() }
        if (ids.isEmpty()) return
        val byId = tracks.associateBy { it.id }
        val q = ids.mapNotNull { byId[it] }
        if (q.isEmpty()) return
        ordered = q
        queue = q
        index = Prefs.int("music.index", 0).coerceIn(0, q.lastIndex)
        pendingSeek = Prefs.string("music.pos", "0").toLongOrNull() ?: 0L
    }

    private fun pruneQueue() {
        val alive = tracks.mapTo(HashSet()) { it.id }
        if (queue.all { it.id in alive }) return
        val cur = current
        if (cur != null && cur.id !in alive) { stop(); return }
        ordered = ordered.filter { it.id in alive }
        queue = queue.filter { it.id in alive }
        index = queue.indexOf(cur)
        saveQueue()
    }

    private fun saveQueue() {
        Prefs.set("music.queue", queue.joinToString(",") { it.id.toString() })
        Prefs.set("music.index", index)
        Prefs.set("music.pos", position().toString())
    }

    // ---- Queue ----

    fun playList(list: List<Track>, at: Int, shuffled: Boolean = shuffle) {
        if (list.isEmpty()) return
        ordered = list
        if (shuffled != shuffle) { shuffle = shuffled; Prefs.set("music.shuffle", shuffled) }
        val startTrack = list[at.coerceIn(0, list.lastIndex)]
        queue = if (shuffle) listOf(startTrack) + (list - startTrack).shuffled() else list
        index = queue.indexOf(startTrack)
        load(true)
    }

    /** Plays an audio file handed over by another app; uses the library entry when the file is in it. */
    fun playUri(uri: Uri) {
        io.execute {
            var name = uri.lastPathSegment?.substringAfterLast('/') ?: "Audio"
            var known: Track? = null
            try {
                ctx.contentResolver.query(uri, null, null, null, null)?.use { c ->
                    if (c.moveToFirst()) {
                        c.getColumnIndex(android.provider.OpenableColumns.DISPLAY_NAME).takeIf { it >= 0 }?.let { name = c.getString(it) ?: name }
                    }
                }
                ctx.contentResolver.query(
                    MediaStore.Audio.Media.EXTERNAL_CONTENT_URI, arrayOf(MediaStore.Audio.Media._ID),
                    "${MediaStore.Audio.Media.DISPLAY_NAME} = ?", arrayOf(name), null,
                )?.use { c -> if (c.moveToFirst()) { val id = c.getLong(0); known = tracks.firstOrNull { it.id == id } } }
            } catch (e: Exception) {
                Log.w(TAG, "lookup failed for $uri: $e")
            }
            var duration = 0L
            if (known == null) {
                val r = android.media.MediaMetadataRetriever()
                try {
                    r.setDataSource(ctx, uri)
                    duration = r.extractMetadata(android.media.MediaMetadataRetriever.METADATA_KEY_DURATION)?.toLongOrNull() ?: 0L
                    r.extractMetadata(android.media.MediaMetadataRetriever.METADATA_KEY_TITLE)?.let { name = it }
                } catch (e: Exception) {
                    Log.w(TAG, "no metadata for $uri: $e")
                } finally {
                    r.release()
                }
            }
            val t = known ?: Track(-uri.hashCode().toLong() - 1, name.substringBeforeLast('.'), "Unknown artist", "Unknown album", -1, duration, uri)
            main.post { playList(listOf(t), 0, false) }
        }
    }

    fun shuffleAll(list: List<Track>) {
        if (list.isNotEmpty()) playList(list, list.indices.random(), true)
    }

    fun jumpTo(i: Int) {
        if (i !in queue.indices) return
        index = i
        load(true)
    }

    fun playNext(t: Track) {
        if (queue.isEmpty()) { playList(listOf(t), 0); return }
        val cur = current
        val q = queue.filter { it.id != t.id || it == cur }.toMutableList()
        val at = q.indexOf(cur) + 1
        if (t != cur) q.add(at, t)
        queue = q
        index = q.indexOf(cur)
        if (ordered.none { it.id == t.id }) ordered = ordered + t
        saveQueue()
    }

    fun removeFromQueue(i: Int) {
        if (i !in queue.indices || i == index) return
        val removed = queue[i]
        queue = queue.toMutableList().apply { removeAt(i) }
        ordered = ordered.filter { it.id != removed.id }
        if (i < index) index--
        saveQueue()
    }

    fun toggleShuffle() {
        shuffle = !shuffle
        Prefs.set("music.shuffle", shuffle)
        val cur = current ?: return
        queue = if (shuffle) listOf(cur) + (ordered - cur).shuffled() else ordered
        index = queue.indexOf(cur)
        saveQueue()
    }

    fun cycleRepeat() {
        repeat = (repeat + 1) % 3
        Prefs.set("music.repeat", repeat)
    }

    // ---- Transport ----

    private fun load(autoplay: Boolean) {
        val t = current ?: return
        pendingSeek = 0
        releasePlayer()
        val p = MediaPlayer()
        player = p
        try {
            p.setAudioAttributes(attrs)
            p.setWakeMode(ctx, PowerManager.PARTIAL_WAKE_LOCK)
            p.setDataSource(ctx, t.uri)
            p.setOnPreparedListener {
                if (player !== p) return@setOnPreparedListener
                prepared = true
                if (pendingSeek > 0) { p.seekTo(pendingSeek, MediaPlayer.SEEK_CLOSEST); pendingSeek = 0 }
                if (autoplay) play() else publish()
            }
            p.setOnCompletionListener { if (player === p) onTrackEnd() }
            p.setOnErrorListener { _, what, extra ->
                Log.w(TAG, "playback error $what/$extra on ${t.uri}")
                if (player === p) { prepared = false; main.post { skipBroken() } }
                true
            }
            p.prepareAsync()
        } catch (e: Exception) {
            Log.w(TAG, "cannot open ${t.uri}: $e")
            main.post { skipBroken() }
        }
        loadArt(t)
        publish()
        saveQueue()
    }

    private var brokenInARow = 0

    private fun skipBroken() {
        if (++brokenInARow >= queue.size || index >= queue.lastIndex) { brokenInARow = 0; stop(); return }
        index++
        load(true)
    }

    private fun onTrackEnd() {
        brokenInARow = 0
        when {
            repeat == 2 -> { player?.seekTo(0); player?.start(); publish() }
            index < queue.lastIndex -> { index++; load(true) }
            repeat == 1 && queue.isNotEmpty() -> { index = 0; load(true) }
            else -> { player?.seekTo(0); playing = false; publish(); saveQueue() }
        }
    }

    fun play() {
        val p = player
        if (current == null) return
        if (p == null || !prepared) {
            if (p == null) { val seek = pendingSeek; load(true); pendingSeek = seek }
            return
        }
        if (audio.requestAudioFocus(focus) != AudioManager.AUDIOFOCUS_REQUEST_GRANTED) return
        p.start()
        brokenInARow = 0
        playing = true
        if (!noisyRegistered) {
            ctx.registerReceiver(noisy, IntentFilter(AudioManager.ACTION_AUDIO_BECOMING_NOISY), Context.RECEIVER_NOT_EXPORTED)
            noisyRegistered = true
        }
        publish()
    }

    fun pause() {
        val p = player ?: return
        if (prepared && p.isPlaying) p.pause()
        playing = false
        if (noisyRegistered) { ctx.unregisterReceiver(noisy); noisyRegistered = false }
        publish()
        saveQueue()
    }

    fun toggle() = if (playing) pause() else play()

    fun next() {
        if (queue.isEmpty()) return
        index = if (index < queue.lastIndex) index + 1 else 0
        load(playing || player != null)
    }

    fun previous() {
        if (queue.isEmpty()) return
        if (position() > 3000 || (index == 0 && repeat != 1)) { seekTo(0); return }
        index = if (index > 0) index - 1 else queue.lastIndex
        load(true)
    }

    fun seekTo(ms: Long) {
        val p = player
        if (p != null && prepared) p.seekTo(ms, MediaPlayer.SEEK_CLOSEST) else pendingSeek = ms
        publish()
    }

    fun position(): Long {
        val p = player
        return if (p != null && prepared) p.currentPosition.toLong() else pendingSeek
    }

    /** Ends playback and clears the queue; the island and notification go away. */
    fun stop() {
        releasePlayer()
        playing = false
        if (noisyRegistered) { ctx.unregisterReceiver(noisy); noisyRegistered = false }
        audio.abandonAudioFocusRequest(focus)
        queue = emptyList(); ordered = emptyList(); index = -1; pendingSeek = 0
        session?.let { it.isActive = false; it.release() }
        session = null
        ctx.stopService(Intent(ctx, MusicService::class.java))
        ctx.getSystemService(NotificationManager::class.java).cancel(NOTIF_ID)
        Prefs.set("music.queue", "")
    }

    private fun releasePlayer() {
        prepared = false
        player?.let { it.setOnCompletionListener(null); it.setOnErrorListener(null); it.release() }
        player = null
    }

    // ---- Art ----

    fun loadArt(t: Track) {
        if (art.containsKey(t.albumId)) return
        io.execute {
            val bmp = try {
                ctx.contentResolver.loadThumbnail(t.uri, Size(640, 640), null)
            } catch (e: Exception) {
                null
            }
            main.post {
                art[t.albumId] = bmp
                if (current?.albumId == t.albumId) publish()
            }
        }
    }

    // ---- System media session and notification ----

    private fun session(): MediaSession = session ?: MediaSession(ctx, "NexiMusic").apply {
        setCallback(object : MediaSession.Callback() {
            override fun onPlay() = play()
            override fun onPause() = pause()
            override fun onSkipToNext() = next()
            override fun onSkipToPrevious() = previous()
            override fun onSeekTo(pos: Long) = seekTo(pos)
            override fun onStop() = stop()
        }, main)
        setSessionActivity(
            PendingIntent.getActivity(
                ctx, 0, Intent(ctx, MusicActivity::class.java).putExtra("now", true),
                PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT,
            ),
        )
        session = this
    }

    private fun publish() {
        val t = current ?: return
        val s = session()
        val cover = art[t.albumId]
        s.setMetadata(
            MediaMetadata.Builder()
                .putString(MediaMetadata.METADATA_KEY_TITLE, t.title)
                .putString(MediaMetadata.METADATA_KEY_ARTIST, t.artist)
                .putString(MediaMetadata.METADATA_KEY_ALBUM, t.album)
                .putLong(MediaMetadata.METADATA_KEY_DURATION, t.duration)
                .apply { if (cover != null) putBitmap(MediaMetadata.METADATA_KEY_ALBUM_ART, cover) }
                .build(),
        )
        s.setPlaybackState(
            PlaybackState.Builder()
                .setActions(
                    PlaybackState.ACTION_PLAY or PlaybackState.ACTION_PAUSE or PlaybackState.ACTION_PLAY_PAUSE or
                        PlaybackState.ACTION_SKIP_TO_NEXT or PlaybackState.ACTION_SKIP_TO_PREVIOUS or
                        PlaybackState.ACTION_SEEK_TO or PlaybackState.ACTION_STOP,
                )
                .setState(if (playing) PlaybackState.STATE_PLAYING else PlaybackState.STATE_PAUSED, position(), if (playing) 1f else 0f)
                .build(),
        )
        s.isActive = true
        if (playing) {
            ctx.startForegroundService(Intent(ctx, MusicService::class.java))
        } else {
            MusicService.instance?.demote()
            ctx.getSystemService(NotificationManager::class.java).notify(NOTIF_ID, notification())
        }
    }

    private fun action(name: String, code: Int) = PendingIntent.getService(
        ctx, code, Intent(ctx, MusicService::class.java).setAction(name), PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT,
    )

    fun notification(): Notification {
        val t = current
        fun act(icon: Int, label: String, name: String, code: Int) =
            Notification.Action.Builder(android.graphics.drawable.Icon.createWithResource(ctx, icon), label, action(name, code)).build()
        return Notification.Builder(ctx, CHANNEL)
            .setSmallIcon(R.drawable.ic_stat_music)
            .setContentTitle(t?.title.orEmpty())
            .setContentText(t?.artist.orEmpty())
            .setLargeIcon(t?.let { art[it.albumId] })
            .setContentIntent(session().controller.sessionActivity)
            .setDeleteIntent(action(MusicService.STOP, 4))
            .setVisibility(Notification.VISIBILITY_PUBLIC)
            .setOngoing(playing)
            .setCategory(Notification.CATEGORY_TRANSPORT)
            .addAction(act(android.R.drawable.ic_media_previous, "Previous", MusicService.PREV, 1))
            .addAction(
                if (playing) act(android.R.drawable.ic_media_pause, "Pause", MusicService.TOGGLE, 2)
                else act(android.R.drawable.ic_media_play, "Play", MusicService.TOGGLE, 2),
            )
            .addAction(act(android.R.drawable.ic_media_next, "Next", MusicService.NEXT, 3))
            .setStyle(Notification.MediaStyle().setMediaSession(session().sessionToken).setShowActionsInCompactView(0, 1, 2))
            .build()
    }
}

/** Keeps playback alive in the background and carries the media notification. */
class MusicService : Service() {
    override fun onBind(intent: Intent?): IBinder? = null

    override fun onCreate() {
        super.onCreate()
        instance = this
    }

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        when (intent?.action) {
            TOGGLE -> Music.toggle()
            NEXT -> Music.next()
            PREV -> Music.previous()
            STOP -> { Music.stop(); return START_NOT_STICKY }
        }
        if (Music.current == null) {
            stopSelf()
        } else if (Music.playing) {
            startForeground(Music.NOTIF_ID, Music.notification(), ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PLAYBACK)
        }
        return START_NOT_STICKY
    }

    /** Paused: keep the notification but let it be swiped away. */
    fun demote() = stopForeground(STOP_FOREGROUND_DETACH)

    override fun onDestroy() {
        instance = null
        super.onDestroy()
    }

    companion object {
        const val TOGGLE = "com.nexiloop.nexios.music.TOGGLE"
        const val NEXT = "com.nexiloop.nexios.music.NEXT"
        const val PREV = "com.nexiloop.nexios.music.PREV"
        const val STOP = "com.nexiloop.nexios.music.STOP"
        @Volatile
        var instance: MusicService? = null
    }
}
