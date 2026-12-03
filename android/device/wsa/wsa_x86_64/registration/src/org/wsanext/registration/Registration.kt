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
package org.wsanext.registration

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.Context
import android.content.Intent
import android.content.SharedPreferences
import android.database.Cursor
import android.graphics.drawable.Icon
import android.net.LocalSocket
import android.net.LocalSocketAddress
import android.net.Uri
import android.util.Log
import java.io.DataInputStream
import java.io.IOException
import java.io.OutputStream
import java.nio.charset.StandardCharsets

/**
 * The one notification: "register this device with Google Play", with the device's Google
 * Services Framework ID. Shown once Play services have the ID, again after every start until
 * the user presses "Done" for that ID (a new installation gets a new ID and a new notification).
 */
internal object Registration {
    const val ACTION_OPEN = "org.wsanext.registration.OPEN"
    const val ACTION_COPY = "org.wsanext.registration.COPY"
    const val ACTION_DONE = "org.wsanext.registration.DONE"
    const val EXTRA_ID = "id"
    const val PAGE = "https://www.google.com/android/uncertified"

    private const val CHANNEL = "registration"
    private const val NOTIFICATION = 1
    private val GSERVICES: Uri = Uri.parse("content://com.google.android.gsf.gservices")
    private const val PREFS = "registration"
    private const val KEY_DONE = "done_for"
    private const val TAG = "WsaNextRegistration"
    private const val ELEVATE_SOCKET = "/dev/socket/wsa_elevate"

    /** The ID as Google's page asks for it (decimal), or null before Play services checked in. */
    fun gsfId(context: Context): String? {
        val fromProvider = gsfIdFromProvider(context)
        return fromProvider ?: gsfIdFromSystem()
    }

    // Play services before 26.x answer every app holding READ_GSERVICES; current ones only
    // Google-signed apps (they log "is not approved to access the device ID" and leave it out).
    private fun gsfIdFromProvider(context: Context): String? {
        return try {
            val cursor = context.contentResolver.query(GSERVICES, null, null, arrayOf("android_id"), null)
                ?: return null
            cursor.use {
                if (!it.moveToFirst() || it.columnCount < 2) return null
                val value = it.getString(1) ?: return null
                if (value.toLongOrNull() == null || value.toLong() == 0L) null else value
            }
        } catch (_: RuntimeException) {
            // No Play services, or the ID is not a number yet.
            null
        }
    }

    // WSA-Next's wsa-elevated hands the ID to this app only (elevate/protocol.h: "GFID").
    private fun gsfIdFromSystem(): String? {
        return try {
            LocalSocket().use { socket ->
                socket.connect(LocalSocketAddress(ELEVATE_SOCKET, LocalSocketAddress.Namespace.FILESYSTEM))
                val out: OutputStream = socket.outputStream
                out.write(byteArrayOf('G'.code.toByte(), 'F'.code.toByte(), 'I'.code.toByte(), 'D'.code.toByte()))
                out.flush()
                val input = DataInputStream(socket.inputStream)
                if (input.readUnsignedByte() != 'G'.code) return null
                val id = ByteArray(input.readUnsignedByte())
                input.readFully(id)
                val text = String(id, StandardCharsets.US_ASCII)
                if (text.toLongOrNull() == null || text.toLong() == 0L) null else text
            }
        } catch (error: IOException) {
            Log.w(TAG, "No device ID from wsa-elevated: $error")
            null
        } catch (error: RuntimeException) {
            Log.w(TAG, "No device ID from wsa-elevated: $error")
            null
        }
    }

    // A click on this app's notification does not come back to Android on WSA (it has no
    // launcher activity, so Windows cannot hand the click over). WSA-Next on Windows shows the
    // notice itself: wsa-elevated reads the ID and hands it to the host (elevate/protocol.h,
    // "RGWN"), whose notification copies it and opens the page in the Windows browser. The
    // answer: 'S' shown there, 'O' registered from Windows before, anything else - not shown.
    private fun offerOnWindows(): Int {
        return try {
            LocalSocket().use { socket ->
                socket.connect(LocalSocketAddress(ELEVATE_SOCKET, LocalSocketAddress.Namespace.FILESYSTEM))
                val out = socket.outputStream
                out.write(byteArrayOf('R'.code.toByte(), 'G'.code.toByte(), 'W'.code.toByte(), 'N'.code.toByte()))
                out.flush()
                DataInputStream(socket.inputStream).readUnsignedByte()
            }
        } catch (error: IOException) {
            Log.w(TAG, "No notice on Windows: $error")
            -1
        } catch (error: RuntimeException) {
            Log.w(TAG, "No notice on Windows: $error")
            -1
        }
    }

    /**
     * Hands the ID to WSA-Next on Windows after every start and check-in, registered or not: the
     * host decides whether to notify (only for an ID not registered from Windows before) and
     * keeps "Register with Google Play" in its notification-area menu either way, so the ID can
     * be copied and the page opened again later - Google may ask for it after an update. Android's
     * own notification appears only without a host, and not again once marked as done.
     */
    fun update(context: Context) {
        val id = gsfId(context) ?: return
        val done = id == prefs(context).getString(KEY_DONE, null)
        when (offerOnWindows()) {
            'S'.code -> context.getSystemService(NotificationManager::class.java).cancel(NOTIFICATION)
            'O'.code -> if (!done) done(context, id)
            else -> if (!done) show(context, id)
        }
    }

    fun done(context: Context, id: String) {
        prefs(context).edit().putString(KEY_DONE, id).apply()
        context.getSystemService(NotificationManager::class.java).cancel(NOTIFICATION)
    }

    private fun prefs(context: Context): SharedPreferences =
        context.createDeviceProtectedStorageContext().getSharedPreferences(PREFS, Context.MODE_PRIVATE)

    private fun show(context: Context, id: String) {
        val manager = context.getSystemService(NotificationManager::class.java)
        manager.createNotificationChannel(
            NotificationChannel(CHANNEL, context.getString(R.string.channel), NotificationManager.IMPORTANCE_DEFAULT)
        )
        val open = button(context, ACTION_OPEN, id, 0)
        val notification = Notification.Builder(context, CHANNEL)
            .setSmallIcon(android.R.drawable.ic_dialog_info)
            .setContentTitle(context.getString(R.string.title))
            .setContentText(context.getString(R.string.text, id))
            .setStyle(Notification.BigTextStyle().bigText(context.getString(R.string.text_long, id)))
            .setContentIntent(open)
            .setOnlyAlertOnce(true)
            .addAction(action(context, R.string.copy, button(context, ACTION_COPY, id, 1)))
            .addAction(action(context, R.string.open, open))
            .addAction(action(context, R.string.done, button(context, ACTION_DONE, id, 2)))
            .build()
        manager.notify(NOTIFICATION, notification)
    }

    private fun button(context: Context, action: String, id: String, request: Int): PendingIntent {
        val intent = Intent(action).setClass(context, ActionReceiver::class.java).putExtra(EXTRA_ID, id)
        return PendingIntent.getBroadcast(
            context, request, intent, PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT
        )
    }

    private fun action(context: Context, label: Int, intent: PendingIntent): Notification.Action =
        Notification.Action.Builder(
            Icon.createWithResource(context, android.R.drawable.ic_menu_info_details),
            context.getString(label),
            intent
        ).build()
}
