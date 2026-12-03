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
