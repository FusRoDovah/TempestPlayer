package io.github.fusrodovah.tempestplayer;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.drawable.Icon;
import android.media.AudioAttributes;
import android.media.AudioFocusRequest;
import android.media.AudioManager;
import android.media.MediaMetadata;
import android.media.session.MediaSession;
import android.media.session.PlaybackState;
import android.os.Handler;
import android.os.Looper;
import android.os.PowerManager;
import android.os.SystemClock;
import android.util.Log;

/**
 * Android's controls for what plays: lock screen, notification and headset buttons. Also shares the sound with other
 * apps, and keeps music playing in the background with PlaybackService. AndroidMediaControls.cpp calls the public
 * methods from any thread; everything else happens on Android's main thread.
 */
public final class MediaControls {
    // As in AndroidMediaControls.cpp.
    static final int PLAY = 0;
    static final int PAUSE = 1;
    static final int STOP = 2;
    static final int NEXT = 3;
    static final int PREVIOUS = 4;
    static final int SEEK = 5;
    private static final int STOPPED = 0;
    private static final int PAUSED = 1;
    private static final int PLAYING = 2;
    private static final int WAITING = 3;

    static final int NOTIFICATION = 1;
    private static final String CHANNEL = "playback";
    /** Paused for this long, the app no longer has to stay awake. */
    private static final long REST_MS = 10 * 60 * 1000;

    private static final Handler main = new Handler(Looper.getMainLooper());
    private static Context context;
    private static MediaSession session;
    private static AudioManager audio;
    private static AudioFocusRequest focus;
    private static PowerManager.WakeLock wakeLock;

    private static String title = "";
    private static String artist = "";
    private static String album = "";
    private static String artworkPath = "";
    private static Bitmap artwork;
    private static boolean hasItem;
    private static boolean isVideo;
    private static int state = STOPPED;
    private static long positionMs;
    private static long positionAt;
    private static long durationMs = -1;
    private static float speed = 1;
    private static boolean canGoNext;

    private static boolean hasFocus;
    private static boolean resumeWithFocus;
    private static boolean rested = true;

    private MediaControls() {}

    static native void command(int command, long value);

    public static void start(Context anyContext) {
        main.post(() -> {
            context = anyContext.getApplicationContext();
            audio = context.getSystemService(AudioManager.class);
            wakeLock = context.getSystemService(PowerManager.class).newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "TempestPlayer:music");
            wakeLock.setReferenceCounted(false);
            context.getSystemService(NotificationManager.class).createNotificationChannel(
                    new NotificationChannel(CHANNEL, "Playback", NotificationManager.IMPORTANCE_LOW));
            session = new MediaSession(context, "TempestPlayer");
            session.setCallback(new MediaSession.Callback() {
                @Override public void onPlay() { command(PLAY, 0); }
                @Override public void onPause() { userPaused(); }
                @Override public void onStop() { command(STOP, 0); }
                @Override public void onSkipToNext() { command(NEXT, 0); }
                @Override public void onSkipToPrevious() { command(PREVIOUS, 0); }
                @Override public void onSeekTo(long position) { command(SEEK, position); }
            }, main);
            session.setSessionActivity(openApp());
            focus = new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
                    .setAudioAttributes(new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA)
                            .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build())
                    .setOnAudioFocusChangeListener(MediaControls::onFocus, main)
                    .build();
            // The headphones were pulled out: do not go on through the speaker.
            context.registerReceiver(new BroadcastReceiver() {
                @Override public void onReceive(Context receiverContext, Intent intent) {
                    if (state == PLAYING || state == WAITING)
                        userPaused();
                }
            }, new IntentFilter(AudioManager.ACTION_AUDIO_BECOMING_NOISY));
        });
    }

    public static void setItem(String newTitle, String newArtist, String newAlbum, String newArtworkPath, boolean video) {
        main.post(() -> {
            title = newTitle;
            artist = newArtist;
            album = newAlbum;
            isVideo = video;
            hasItem = true;
            if (!newArtworkPath.equals(artworkPath)) {
                artworkPath = newArtworkPath;
                artwork = newArtworkPath.isEmpty() ? null : BitmapFactory.decodeFile(newArtworkPath);
            }
            showMetadata();
            update();
        });
    }

    public static void clear() {
        main.post(() -> {
            hasItem = false;
            state = STOPPED;
            update();
        });
    }

    public static void setState(int newState) {
        main.post(() -> {
            state = newState;
            boolean plays = state == PLAYING || state == WAITING;
            if (plays && !hasFocus) {
                resumeWithFocus = false;
                hasFocus = audio.requestAudioFocus(focus) == AudioManager.AUDIOFOCUS_REQUEST_GRANTED;
                if (!hasFocus) // For example during a call.
                    command(PAUSE, 0);
            } else if (!plays && hasFocus && !resumeWithFocus) {
                audio.abandonAudioFocusRequest(focus);
                hasFocus = false;
            }
            update();
        });
    }

    public static void setTimeline(long newPositionMs, long newDurationMs) {
        main.post(() -> {
            positionMs = newPositionMs;
            positionAt = SystemClock.elapsedRealtime();
            if (durationMs != newDurationMs) {
                durationMs = newDurationMs;
                showMetadata();
            }
            showState();
        });
    }

    public static void setSpeed(float newSpeed) {
        main.post(() -> {
            speed = newSpeed;
            showState();
        });
    }

    public static void setCanGoNext(boolean possible) {
        main.post(() -> {
            if (canGoNext == possible)
                return;
            canGoNext = possible;
            update();
        });
    }

    private static void userPaused() {
        resumeWithFocus = false; // A call that ends must not undo it.
        command(PAUSE, 0);
    }

    private static void onFocus(int change) {
        boolean plays = state == PLAYING || state == WAITING;
        if (change == AudioManager.AUDIOFOCUS_GAIN) {
            hasFocus = true;
            if (resumeWithFocus)
                command(PLAY, 0);
            resumeWithFocus = false;
        } else if (change == AudioManager.AUDIOFOCUS_LOSS) {
            hasFocus = false;
            resumeWithFocus = false;
            if (plays)
                command(PAUSE, 0);
        } else if (change == AudioManager.AUDIOFOCUS_LOSS_TRANSIENT && plays) {
            resumeWithFocus = true;
            command(PAUSE, 0);
        } // Android itself lowers the volume for short sounds.
    }

    private static final Runnable rest = () -> {
        rested = true;
        update();
    };

    /** Shows the present state everywhere. */
    private static void update() {
        boolean plays = state == PLAYING || state == WAITING;
        main.removeCallbacks(rest);
        if (plays)
            rested = false;
        else if (!rested)
            main.postDelayed(rest, REST_MS);

        showState();
        session.setActive(hasItem && state != STOPPED && !rested);
        if (plays && !isVideo)
            wakeLock.acquire(12 * 60 * 60 * 1000L);
        else
            wakeLock.release();

        // Videos pause when nobody sees them, so only music needs the service.
        if (hasItem && !isVideo && state != STOPPED && !rested)
            PlaybackService.show(context, notification());
        else
            PlaybackService.hide(context);
    }

    private static void showMetadata() {
        MediaMetadata.Builder data = new MediaMetadata.Builder()
                .putString(MediaMetadata.METADATA_KEY_TITLE, title)
                .putString(MediaMetadata.METADATA_KEY_ARTIST, artist)
                .putString(MediaMetadata.METADATA_KEY_ALBUM, album)
                .putLong(MediaMetadata.METADATA_KEY_DURATION, durationMs);
        if (artwork != null)
            data.putBitmap(MediaMetadata.METADATA_KEY_ALBUM_ART, artwork);
        session.setMetadata(data.build());
    }

    private static void showState() {
        long actions = PlaybackState.ACTION_PLAY | PlaybackState.ACTION_PAUSE | PlaybackState.ACTION_PLAY_PAUSE
                | PlaybackState.ACTION_STOP | PlaybackState.ACTION_SKIP_TO_PREVIOUS;
        if (canGoNext)
            actions |= PlaybackState.ACTION_SKIP_TO_NEXT;
        if (durationMs > 0)
            actions |= PlaybackState.ACTION_SEEK_TO;
        int shown = state == PLAYING ? PlaybackState.STATE_PLAYING : state == WAITING ? PlaybackState.STATE_BUFFERING
                : state == PAUSED ? PlaybackState.STATE_PAUSED : PlaybackState.STATE_STOPPED;
        session.setPlaybackState(new PlaybackState.Builder().setActions(actions)
                .setState(shown, positionMs, state == PLAYING ? speed : 0, positionAt).build());
    }

    private static PendingIntent openApp() {
        Intent open = context.getPackageManager().getLaunchIntentForPackage(context.getPackageName());
        return PendingIntent.getActivity(context, 0, open, PendingIntent.FLAG_IMMUTABLE);
    }

    private static Notification.Action action(int icon, String text, int command) {
        Intent intent = new Intent(context, PlaybackService.class).setAction(Integer.toString(command));
        return new Notification.Action.Builder(Icon.createWithResource(context, icon), text,
                PendingIntent.getService(context, command, intent, PendingIntent.FLAG_IMMUTABLE)).build();
    }

    private static Notification notification() {
        boolean plays = state == PLAYING || state == WAITING;
        Notification.Builder builder = new Notification.Builder(context, CHANNEL)
                .setSmallIcon(context.getResources().getIdentifier("ic_playing", "drawable", context.getPackageName()))
                .setContentTitle(title)
                .setContentText(artist)
                .setLargeIcon(artwork)
                .setContentIntent(openApp())
                .setCategory(Notification.CATEGORY_TRANSPORT)
                .setVisibility(Notification.VISIBILITY_PUBLIC)
                .setOngoing(plays)
                .setShowWhen(false)
                .addAction(action(android.R.drawable.ic_media_previous, "Previous", PREVIOUS))
                .addAction(plays ? action(android.R.drawable.ic_media_pause, "Pause", PAUSE)
                        : action(android.R.drawable.ic_media_play, "Play", PLAY));
        if (canGoNext)
            builder.addAction(action(android.R.drawable.ic_media_next, "Next", NEXT));
        Notification.MediaStyle style = new Notification.MediaStyle().setMediaSession(session.getSessionToken());
        return builder.setStyle(canGoNext ? style.setShowActionsInCompactView(0, 1, 2) : style.setShowActionsInCompactView(0, 1)).build();
    }

    /** A button of the notification. */
    static void press(int command) {
        if (command == PAUSE)
            userPaused();
        else
            command(command, 0);
    }

    static void warn(String what, Exception e) {
        Log.w("TempestPlayer", what + ": " + e.getClass().getSimpleName());
    }
}
