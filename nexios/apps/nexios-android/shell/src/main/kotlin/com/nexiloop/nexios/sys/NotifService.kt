package com.nexiloop.nexios.sys

import android.service.notification.NotificationListenerService
import android.service.notification.StatusBarNotification

class NotifService : NotificationListenerService() {
    override fun onListenerConnected() {
        instance = this
        NotifStore.reset(activeNotifications?.toList().orEmpty(), currentRanking)
    }

    override fun onListenerDisconnected() {
        instance = null
    }

    override fun onNotificationPosted(sbn: StatusBarNotification, rankingMap: RankingMap) {
        NotifStore.posted(sbn, rankingMap)
        Link.notifPosted(sbn)
        val r = Ranking()
        if (rankingMap.getRanking(sbn.key, r) && !r.isSuspended && r.matchesInterruptionFilter()) Island.headsUp(sbn, r.importance)
    }

    override fun onNotificationRemoved(sbn: StatusBarNotification, rankingMap: RankingMap, reason: Int) {
        NotifStore.removed(sbn)
        Link.notifRemoved(sbn)
        Island.forget(sbn.key)
    }

    override fun onNotificationRankingUpdate(rankingMap: RankingMap) {
        NotifStore.ranking(rankingMap)
    }

    companion object {
        @Volatile
        var instance: NotifService? = null
    }
}
