package dk.jakob.bikecomputer

import android.content.Context
import android.content.res.Configuration
import androidx.appcompat.app.AppCompatDelegate
import androidx.core.os.LocaleListCompat
import java.util.Locale

object LocaleHelper {
    const val SYSTEM = "system"
    const val DA = "da"
    const val EN = "en"

    fun apply(language: String) {
        val locales = when (language) {
            DA -> LocaleListCompat.forLanguageTags("da")
            EN -> LocaleListCompat.forLanguageTags("en")
            else -> LocaleListCompat.getEmptyLocaleList()
        }
        AppCompatDelegate.setApplicationLocales(locales)
    }

    fun deviceLanguage(language: String): Int {
        val tag = when (language) {
            DA, EN -> language
            else -> {
                val app = AppCompatDelegate.getApplicationLocales().toLanguageTags()
                if (app.isNotBlank()) app else Locale.getDefault().language
            }
        }
        return if (tag.startsWith("da")) 0 else 1
    }

    fun speechLocale(language: String): Locale {
        return if (deviceLanguage(language) == 0) Locale("da", "DK") else Locale.US
    }

    fun load(context: Context): String {
        return context.getSharedPreferences("bike", Context.MODE_PRIVATE)
            .getString("language", SYSTEM) ?: SYSTEM
    }

    fun localizedContext(context: Context): Context {
        val language = load(context)
        if (language == SYSTEM) {
            return context
        }
        val locale = if (language == DA) Locale("da", "DK") else Locale.US
        val config = Configuration(context.resources.configuration)
        config.setLocale(locale)
        return context.createConfigurationContext(config)
    }
}
