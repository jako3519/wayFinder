package dk.jakob.bikecomputer.route

data class GeoPoint(val lat: Double, val lon: Double, val name: String = "")

object Gpx {
    private val point = Regex(
        """<(?:trkpt|rtept)\b[^>]*\blat="([^"]+)"[^>]*\blon="([^"]+)"|<(?:trkpt|rtept)\b[^>]*\blon="([^"]+)"[^>]*\blat="([^"]+)"""",
        RegexOption.IGNORE_CASE,
    )

    fun parsePoints(xml: String): List<GeoPoint> {
        val out = mutableListOf<GeoPoint>()
        for (m in point.findAll(xml)) {
            val lat: Double
            val lon: Double
            if (m.groupValues[1].isNotEmpty()) {
                lat = m.groupValues[1].toDouble()
                lon = m.groupValues[2].toDouble()
            } else {
                lon = m.groupValues[3].toDouble()
                lat = m.groupValues[4].toDouble()
            }
            out.add(GeoPoint(lat, lon))
        }
        return out
    }

    fun lengthKm(points: List<GeoPoint>): Double {
        var m = 0.0
        for (i in 1 until points.size) {
            m += haversineM(points[i - 1], points[i])
        }
        return m / 1000.0
    }

    fun haversineM(a: GeoPoint, b: GeoPoint): Double {
        val r = 6371000.0
        val p1 = Math.toRadians(a.lat)
        val p2 = Math.toRadians(b.lat)
        val dp = Math.toRadians(b.lat - a.lat)
        val dl = Math.toRadians(b.lon - a.lon)
        val h = Math.sin(dp / 2) * Math.sin(dp / 2) +
            Math.cos(p1) * Math.cos(p2) * Math.sin(dl / 2) * Math.sin(dl / 2)
        return 2 * r * Math.asin(Math.sqrt(h))
    }
}
