package com.nexiloop.nexios.sys

import android.service.notification.NotificationListenerService.RankingMap
import android.service.notification.StatusBarNotification
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.getValue
import androidx.compose.runtime.setValue

/** Live list of active notifications, observed by the panel, lock screen and island. */
object NotifStore {
    val items = mutableStateListOf<StatusBarNotification>()
    private var rankingMap by androidx.compose.runtime.mutableStateOf<RankingMap?>(null)

    fun silent(key: String): Boolean {
        val rank = android.service.notification.NotificationListenerService.Ranking()
        return rankingMap?.getRanking(key, rank) == true &&
            rank.importance < android.app.NotificationManager.IMPORTANCE_DEFAULT
    }

    fun reset(list: List<StatusBarNotification>, map: RankingMap?) {
        rankingMap = map
        items.clear()
        items.addAll(sorted(list))
    }

    fun posted(sbn: StatusBarNotification, map: RankingMap) {
        rankingMap = map
        val next = items.filter { it.key != sbn.key } + sbn
        items.clear()
        items.addAll(sorted(next))
    }

    fun removed(sbn: StatusBarNotification) {
        items.removeAll { it.key == sbn.key }
    }

    fun ranking(map: RankingMap) {
        rankingMap = map
        val next = sorted(items.toList())
        items.clear()
        items.addAll(next)
    }

    private fun sorted(list: List<StatusBarNotification>): List<StatusBarNotification> {
        val order = rankingMap?.orderedKeys?.withIndex()?.associate { it.value to it.index }.orEmpty()
        return list.sortedBy { order[it.key] ?: Int.MAX_VALUE }
    }
}
