package com.ptagliav.stemsplit

import android.Manifest
import android.content.Intent
import android.content.pm.PackageManager
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.os.Environment
import android.provider.Settings
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.compose.material3.MaterialTheme
import androidx.core.app.ActivityCompat
import androidx.core.content.ContextCompat
import com.ptagliav.stemsplit.ui.MainScreen
import com.ptagliav.stemsplit.ui.PolyMetronomeColorScheme

class MainActivity : ComponentActivity() {

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        requestStoragePermissionOnce()
        val modelsDir = java.io.File(filesDir, "models").apply { mkdirs() }
        NativePlayer.setModelsDir(modelsDir.absolutePath)
        NativePlayer.init()

        setContent {
            MaterialTheme(colorScheme = PolyMetronomeColorScheme) {
                MainScreen(statusText = "Audio Engine Ready")
            }
        }
    }

    private fun requestStoragePermissionOnce() {
        val prefs = getSharedPreferences("stemsplit_prefs", MODE_PRIVATE)
        if (prefs.getBoolean("asked_storage_perm", false)) return
        prefs.edit().putBoolean("asked_storage_perm", true).apply()

        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            if (ContextCompat.checkSelfPermission(this, Manifest.permission.READ_MEDIA_AUDIO) != PackageManager.PERMISSION_GRANTED) {
                ActivityCompat.requestPermissions(this, arrayOf(Manifest.permission.READ_MEDIA_AUDIO), 101)
            }
        } else if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            if (!Environment.isExternalStorageManager()) {
                try {
                    val intent = Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION)
                    intent.data = Uri.parse("package:$packageName")
                    startActivity(intent)
                } catch (_: Exception) { }
            }
        } else {
            if (ContextCompat.checkSelfPermission(this, Manifest.permission.READ_EXTERNAL_STORAGE) != PackageManager.PERMISSION_GRANTED) {
                ActivityCompat.requestPermissions(this, arrayOf(Manifest.permission.READ_EXTERNAL_STORAGE), 102)
            }
        }
    }

    override fun onDestroy() {
        super.onDestroy()
        NativePlayer.unload()
    }
}
