package dk.jakob.bikecomputer.data

import android.content.Context

data class AppSettings(
    val llmBaseUrl: String = "https://api.openai.com/v1",
    val llmApiKey: String = "",
    val llmModel: String = "gpt-4o-mini",
    val routingEngine: String = "brouter",
    val routingApiKey: String = "",
    val tcpHost: String = "192.168.1.10",
    val tcpPort: Int = 8765,
    val useTcp: Boolean = true,
    val language: String = "system",
)

class SettingsStore(context: Context) {
    private val prefs = context.getSharedPreferences("bike", Context.MODE_PRIVATE)

    fun load(): AppSettings = AppSettings(
        llmBaseUrl = prefs.getString("llmBaseUrl", "https://api.openai.com/v1") ?: "",
        llmApiKey = prefs.getString("llmApiKey", "") ?: "",
        llmModel = prefs.getString("llmModel", "gpt-4o-mini") ?: "gpt-4o-mini",
        routingEngine = prefs.getString("routingEngine", "brouter") ?: "brouter",
        routingApiKey = prefs.getString("routingApiKey", "") ?: "",
        tcpHost = prefs.getString("tcpHost", "192.168.1.10") ?: "192.168.1.10",
        tcpPort = prefs.getInt("tcpPort", 8765),
        useTcp = prefs.getBoolean("useTcp", true),
        language = prefs.getString("language", "system") ?: "system",
    )

    fun save(s: AppSettings) {
        prefs.edit()
            .putString("llmBaseUrl", s.llmBaseUrl)
            .putString("llmApiKey", s.llmApiKey)
            .putString("llmModel", s.llmModel)
            .putString("routingEngine", s.routingEngine)
            .putString("routingApiKey", s.routingApiKey)
            .putString("tcpHost", s.tcpHost)
            .putInt("tcpPort", s.tcpPort)
            .putBoolean("useTcp", s.useTcp)
            .putString("language", s.language)
            .apply()
    }
}
