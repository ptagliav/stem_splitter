package com.ptagliav.stemsplit

import android.os.Bundle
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
        NativePlayer.init()

        setContent {
            MaterialTheme(colorScheme = PolyMetronomeColorScheme) {
                MainScreen(statusText = "Audio Engine Ready")
            }
        }
    }

    override fun onDestroy() {
        super.onDestroy()
        NativePlayer.unload()
    }
}
