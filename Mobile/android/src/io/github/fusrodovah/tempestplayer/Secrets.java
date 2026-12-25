package io.github.fusrodovah.tempestplayer;

import android.security.keystore.KeyGenParameterSpec;
import android.security.keystore.KeyProperties;
import android.util.Base64;
import android.util.Log;

import java.nio.charset.StandardCharsets;
import java.security.KeyStore;
import java.util.Arrays;

import javax.crypto.Cipher;
import javax.crypto.KeyGenerator;
import javax.crypto.SecretKey;
import javax.crypto.spec.GCMParameterSpec;

/** Encrypts text with a key that stays in Android's key store. Called from AndroidKeyStore.cpp. */
public final class Secrets {
    private static final String STORE = "AndroidKeyStore";
    private static final String ALIAS = "secrets";
    private static final int IV_BYTES = 12;

    private Secrets() {}

    private static synchronized SecretKey key() throws Exception {
        KeyStore store = KeyStore.getInstance(STORE);
        store.load(null);
        if (store.getKey(ALIAS, null) instanceof SecretKey existing)
            return existing;
        KeyGenerator generator = KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES, STORE);
        generator.init(new KeyGenParameterSpec.Builder(ALIAS, KeyProperties.PURPOSE_ENCRYPT | KeyProperties.PURPOSE_DECRYPT)
                .setBlockModes(KeyProperties.BLOCK_MODE_GCM)
                .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE)
                .setKeySize(256)
                .build());
        return generator.generateKey();
    }

    /** Null if it failed. */
    public static String encrypt(String text) {
        try {
            Cipher cipher = Cipher.getInstance("AES/GCM/NoPadding");
            cipher.init(Cipher.ENCRYPT_MODE, key());
            byte[] iv = cipher.getIV();
            byte[] data = cipher.doFinal(text.getBytes(StandardCharsets.UTF_8));
            byte[] all = Arrays.copyOf(iv, iv.length + data.length);
            System.arraycopy(data, 0, all, iv.length, data.length);
            return Base64.encodeToString(all, Base64.NO_WRAP);
        } catch (Exception e) {
            Log.w("TempestPlayer", "Could not encrypt: " + e.getClass().getSimpleName());
            return null;
        }
    }

    /** Null if it failed. */
    public static String decrypt(String text) {
        try {
            byte[] all = Base64.decode(text, Base64.NO_WRAP);
            Cipher cipher = Cipher.getInstance("AES/GCM/NoPadding");
            cipher.init(Cipher.DECRYPT_MODE, key(), new GCMParameterSpec(128, all, 0, IV_BYTES));
            return new String(cipher.doFinal(all, IV_BYTES, all.length - IV_BYTES), StandardCharsets.UTF_8);
        } catch (Exception e) {
            Log.w("TempestPlayer", "Could not decrypt: " + e.getClass().getSimpleName());
            return null;
        }
    }
}
