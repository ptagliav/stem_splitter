package com.ptagliav.stemsplit

import android.content.Intent
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.os.Environment
import android.provider.Settings
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.compose.material3.MaterialTheme
import com.ptagliav.stemsplit.ui.MainScreen
import com.ptagliav.stemsplit.ui.PolyMetronomeColorScheme

class MainActivity : ComponentActivity() {

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        requestStoragePermissionIfNeeded()
        val modelsDir = java.io.File(filesDir, "models").apply { mkdirs() }
        NativePlayer.setModelsDir(modelsDir.absolutePath)
        NativePlayer.init()

        setContent {
            MaterialTheme(colorScheme = PolyMetronomeColorScheme) {
                MainScreen(statusText = "Audio Engine Ready")
            }
        }
    }

    private fun requestStoragePermissionIfNeeded() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            if (!Environment.isExternalStorageManager()) {
                try {
                    val intent = Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION)
                    intent.data = Uri.parse("package:$packageName")
                    startActivity(intent)
                } catch (e: Exception) {
                    val intent = Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION)
                    startActivity(intent)
                }
            }
        }
    }

    override fun onDestroy() {
        super.onDestroy()
        NativePlayer.unload()
    }
}
