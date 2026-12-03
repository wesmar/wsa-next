// WSA-Next © 2026 Marek Wesołowski - wesmar
package org.wsanext.registration

import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent

/**
 * Android has started, or Play services have checked in with Google (which is when a new
 * installation gets its ID). Anyone may send these; the receiver only looks the ID up again.
 */
class TriggerReceiver : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent) {
        val pending = goAsync() // the provider query must not hold the main thread
        Thread({
            try {
                Registration.update(context)
            } finally {
                pending.finish()
            }
        }, "WsaNextRegistration").start()
    }
}
