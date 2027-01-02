package dk.jakob.bikecomputer

import dk.jakob.bikecomputer.protocol.BikeProtocol
import dk.jakob.bikecomputer.route.Gpx
import dk.jakob.bikecomputer.route.Planner
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertTrue
import org.junit.Test

class ProtocolTest {
    @Test
    fun frameRoundTrip() {
        val payload = byteArrayOf(BikeProtocol.CTRL_START_NAV.toByte())
        val raw = BikeProtocol.encode(BikeProtocol.CTRL, 7, payload)
        val frame = BikeProtocol.decode(raw)
        assertNotNull(frame)
        assertEquals(BikeProtocol.CTRL, frame!!.type)
        assertEquals(7, frame.seq)
        assertEquals(BikeProtocol.CTRL_START_NAV, frame.payload[0].toInt())
    }

    @Test
    fun fieldsFrameRoundTrip() {
        val payload = byteArrayOf(4, 0, 4, 5, 1, 2, 3)
        val raw = BikeProtocol.encode(BikeProtocol.FIELDS, 9, payload)
        val frame = BikeProtocol.decode(raw)
        assertNotNull(frame)
        assertEquals(BikeProtocol.FIELDS, frame!!.type)
        assertEquals(4, frame.payload[0].toInt())
        assertEquals(5, frame.payload[3].toInt())
    }

    @Test
    fun badCrcRejected() {
        val raw = BikeProtocol.encode(BikeProtocol.CTRL, 1, byteArrayOf(1))
        raw[raw.lastIndex] = (raw.last().toInt() xor 0xff).toByte()
        assertEquals(null, BikeProtocol.decode(raw))
    }

    @Test
    fun reassemblyAcrossChunks() {
        val raw = BikeProtocol.encode(BikeProtocol.CTRL, 3, byteArrayOf(2))
        val r = BikeProtocol.Reassembler()
        assertTrue(r.push(raw.copyOfRange(0, 4)).isEmpty())
        val frames = r.push(raw.copyOfRange(4, raw.size))
        assertEquals(1, frames.size)
        assertEquals(3, frames[0].seq)
    }

    @Test
    fun gpxParsesTrackPoints() {
        val xml = """
            <gpx><trk><trkseg>
            <trkpt lat="56.15" lon="10.21"></trkpt>
            <trkpt lat="56.16" lon="10.22"></trkpt>
            </trkseg></trk></gpx>
        """.trimIndent()
        val pts = Gpx.parsePoints(xml)
        assertEquals(2, pts.size)
        assertTrue(Gpx.lengthKm(pts) > 1.0)
    }

    @Test
    fun planJsonAndBrouterUrl() {
        val plan = Planner.parsePlan(
            """{"waypoints":[{"name":"A","lat":56.15,"lon":10.21},{"name":"B","lat":56.16,"lon":10.22}],"profile":"trekking","notes":"kort"}""",
        )
        assertEquals(2, plan.waypoints.size)
        val url = Planner.brouterUrl(plan)
        assertTrue(url.contains("brouter.de"))
        assertTrue(url.contains("profile=trekking"))
    }
}
