// WSA-Next © 2026 Marek Wesołowski - wesmar
package org.wsanext.registration

import android.content.BroadcastReceiver
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.content.Intent
import android.net.Uri
import android.widget.Toast

/** The notification's buttons (where Android's notification is shown): copy the ID, open the page, or done. */
class ActionReceiver : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent) {
        val id = intent.getStringExtra(Registration.EXTRA_ID) ?: return
        when (intent.action) {
            Registration.ACTION_COPY -> {
                context.getSystemService(ClipboardManager::class.java)
                    .setPrimaryClip(ClipData.newPlainText(context.getString(R.string.clip_label), id))
                Toast.makeText(context, R.string.copied, Toast.LENGTH_SHORT).show()
            }
            Registration.ACTION_OPEN -> {
                context.startActivity(
                    Intent(Intent.ACTION_VIEW, Uri.parse(Registration.PAGE))
                        .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
                )
            }
            Registration.ACTION_DONE -> Registration.done(context, id)
        }
    }
}
