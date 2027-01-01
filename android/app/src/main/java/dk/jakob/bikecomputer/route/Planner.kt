package dk.jakob.bikecomputer.route

import org.json.JSONArray
import org.json.JSONObject
import java.net.HttpURLConnection
import java.net.URL
import java.net.URLEncoder

data class PlanRequest(
    val waypoints: List<GeoPoint>,
    val profile: String,
    val notes: String,
)

data class PlannedRoute(
    val gpx: String,
    val points: List<GeoPoint>,
    val distanceKm: Double,
    val notes: String,
)

object Planner {
    fun llmJsonPrompt(userText: String): String {
        return """
            You plan bicycle routes. Reply with JSON only, no markdown.
            Schema:
            {"waypoints":[{"name":"string","lat":number,"lon":number}],"profile":"trekking|fastbike|shortest","notes":"short Danish summary"}
            Rules:
            - First waypoint is the start, last is the end. For a loop, end near the start.
            - Include via points for sights or cycle paths the user asked for.
            - Coordinates are WGS84 decimal degrees.
            - 2 to 8 waypoints.
            User request:
            $userText
        """.trimIndent()
    }

    fun parsePlan(jsonText: String): PlanRequest {
        val cleaned = jsonText.trim().removePrefix("```json").removePrefix("```").removeSuffix("```").trim()
        val obj = JSONObject(cleaned)
        val arr = obj.getJSONArray("waypoints")
        val pts = mutableListOf<GeoPoint>()
        for (i in 0 until arr.length()) {
            val w = arr.getJSONObject(i)
            pts.add(GeoPoint(w.getDouble("lat"), w.getDouble("lon"), w.optString("name")))
        }
        require(pts.size >= 2) { "LLM returned fewer than 2 waypoints" }
        return PlanRequest(pts, obj.optString("profile", "trekking"), obj.optString("notes"))
    }

    fun askLlm(baseUrl: String, apiKey: String, model: String, userText: String): PlanRequest {
        val root = baseUrl.trimEnd('/')
        val url = if (root.endsWith("/chat/completions")) root else "$root/chat/completions"
        val body = JSONObject()
            .put("model", model)
            .put("temperature", 0.2)
            .put(
                "messages",
                JSONArray()
                    .put(JSONObject().put("role", "system").put("content", "Return JSON only."))
                    .put(JSONObject().put("role", "user").put("content", llmJsonPrompt(userText))),
            )
        val response = http(
            url,
            "POST",
            body.toString(),
            mapOf(
                "Authorization" to "Bearer $apiKey",
                "Content-Type" to "application/json",
            ),
        )
        val content = JSONObject(response)
            .getJSONArray("choices")
            .getJSONObject(0)
            .getJSONObject("message")
            .getString("content")
        return parsePlan(content)
    }

    fun route(engine: String, apiKey: String, plan: PlanRequest): PlannedRoute {
        val gpx = when (engine) {
            "ors" -> routeOrs(apiKey, plan)
            "graphhopper" -> routeGraphHopper(apiKey, plan)
            else -> routeBrouter(plan)
        }
        val points = Gpx.parsePoints(gpx)
        require(points.size >= 2) { "Routing engine returned no track" }
        return PlannedRoute(gpx, points, Gpx.lengthKm(points), plan.notes)
    }

    fun brouterUrl(plan: PlanRequest): String {
        val lonlats = plan.waypoints.joinToString("|") { "${it.lon},${it.lat}" }
        val profile = plan.profile.ifBlank { "trekking" }
        return "https://brouter.de/brouter?lonlats=${URLEncoder.encode(lonlats, "UTF-8")}" +
            "&profile=${URLEncoder.encode(profile, "UTF-8")}&alternativeidx=0&format=gpx"
    }

    private fun routeBrouter(plan: PlanRequest): String = http(brouterUrl(plan), "GET", null, emptyMap())

    private fun routeOrs(apiKey: String, plan: PlanRequest): String {
        require(apiKey.isNotBlank()) { "OpenRouteService needs an API key in settings" }
        val coords = JSONArray()
        plan.waypoints.forEach { coords.put(JSONArray().put(it.lon).put(it.lat)) }
        val body = JSONObject().put("coordinates", coords)
        return http(
            "https://api.openrouteservice.org/v2/directions/cycling-regular/gpx",
            "POST",
            body.toString(),
            mapOf(
                "Authorization" to apiKey,
                "Content-Type" to "application/json",
            ),
        )
    }

    private fun routeGraphHopper(apiKey: String, plan: PlanRequest): String {
        require(apiKey.isNotBlank()) { "GraphHopper needs an API key in settings" }
        val points = plan.waypoints.joinToString("&") { "point=${it.lat},${it.lon}" }
        val url = "https://graphhopper.com/api/1/route?$points&profile=bike&points_encoded=false&type=gpx&key=" +
            URLEncoder.encode(apiKey, "UTF-8")
        return http(url, "GET", null, emptyMap())
    }

    private fun http(url: String, method: String, body: String?, headers: Map<String, String>): String {
        val conn = (URL(url).openConnection() as HttpURLConnection).apply {
            requestMethod = method
            connectTimeout = 20000
            readTimeout = 45000
            headers.forEach { (k, v) -> setRequestProperty(k, v) }
            setRequestProperty("User-Agent", "JakobBikeComputer/1.0")
            if (body != null) {
                doOutput = true
                outputStream.use { it.write(body.toByteArray()) }
            }
        }
        val stream = if (conn.responseCode in 200..299) conn.inputStream else conn.errorStream
        val text = stream?.bufferedReader()?.readText().orEmpty()
        if (conn.responseCode !in 200..299) {
            throw IllegalStateException("HTTP ${conn.responseCode}: ${text.take(240)}")
        }
        return text
    }
}
