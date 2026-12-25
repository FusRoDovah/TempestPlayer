package io.github.fusrodovah.tempestplayer;

import android.app.Notification;
import android.app.NotificationManager;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.os.IBinder;

/** Tells Android that music plays, so that it does not stop the app in the background. Plays nothing itself. */
public final class PlaybackService extends Service {
    private static Notification notification; // Null while the service is not wanted.
    private static PlaybackService running;

    static void show(Context context, Notification newNotification) {
        notification = newNotification;
        try {
            if (running == null)
                context.startForegroundService(new Intent(context, PlaybackService.class));
            else
                context.getSystemService(NotificationManager.class).notify(MediaControls.NOTIFICATION, notification);
        } catch (IllegalStateException e) { // Not allowed from the background. Music plays on for a while.
            MediaControls.warn("Could not start the service", e);
        }
    }

    static void hide(Context context) {
        notification = null;
        if (running != null)
            running.finish();
    }

    private void finish() {
        running = null;
        stopForeground(STOP_FOREGROUND_REMOVE);
        stopSelf();
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        String button = intent == null ? null : intent.getAction();
        if (button != null) {
            if (notification != null)
                MediaControls.press(Integer.parseInt(button));
            else if (running == null)
                stopSelf(startId);
            return START_NOT_STICKY;
        }
        // Android insists on a notification after startForegroundService(), even if it is no longer wanted.
        running = this;
        startForeground(MediaControls.NOTIFICATION, notification != null ? notification
                : new Notification.Builder(this, "playback").setSmallIcon(android.R.drawable.ic_media_play).build());
        if (notification == null)
            finish();
        return START_NOT_STICKY;
    }

    @Override
    public void onDestroy() {
        if (running == this)
            running = null;
    }

    /** The user swiped the app away. */
    @Override
    public void onTaskRemoved(Intent intent) {
        MediaControls.command(MediaControls.STOP, 0);
        finish();
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }
}
