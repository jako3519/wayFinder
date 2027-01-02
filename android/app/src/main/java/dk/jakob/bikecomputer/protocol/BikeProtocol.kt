package dk.jakob.bikecomputer.protocol

/**
 * Framed messages shared with the bike computer.
 * See docs/ble-protocol.md.
 */
object BikeProtocol {
    const val MAGIC0 = 0x42
    const val MAGIC1 = 0x43
    const val VERSION = 1
    const val HEADER_LEN = 9
    const val MAX_PAYLOAD = 480

    const val ROUTE_BEGIN = 0x01
    const val ROUTE_CHUNK = 0x02
    const val ROUTE_END = 0x03
    const val ROUTE_ACK = 0x04
    const val ROUTE_RESUME = 0x05
    const val RIDE_DATA = 0x10
    const val RIDE_BEGIN = 0x11
    const val RIDE_CHUNK = 0x12
    const val RIDE_END = 0x13
    const val CTRL = 0x20
    const val CTRL_ACK = 0x21
    const val SETTINGS = 0x22
    const val FIELDS = 0x23

    const val CTRL_START_NAV = 1
    const val CTRL_STOP_NAV = 2
    const val CTRL_WAKE = 3
    const val CTRL_SLEEP = 4
    const val CTRL_START_RIDE = 5
    const val CTRL_STOP_RIDE = 6
    const val CTRL_GET_STATUS = 7
    const val CTRL_SYNC_RIDE = 8
    const val CTRL_PAUSE_RIDE = 9
    const val CTRL_LAP = 10
    const val SET_LANGUAGE = 3

    const val FMT_GPX = 0

    const val SERVICE = "6b1c0001-8f3a-4c2e-9d71-2a7e5b90c4f1"
    const val ROUTE_CTRL = "6b1c0002-8f3a-4c2e-9d71-2a7e5b90c4f1"
    const val ROUTE_DATA = "6b1c0003-8f3a-4c2e-9d71-2a7e5b90c4f1"
    const val ROUTE_STAT = "6b1c0004-8f3a-4c2e-9d71-2a7e5b90c4f1"
    const val RIDE = "6b1c0005-8f3a-4c2e-9d71-2a7e5b90c4f1"
    const val DEV_CTRL = "6b1c0006-8f3a-4c2e-9d71-2a7e5b90c4f1"
    const val DEV_INFO = "6b1c0007-8f3a-4c2e-9d71-2a7e5b90c4f1"

    data class Frame(
        val type: Int,
        val seq: Int,
        val flags: Int,
        val payload: ByteArray,
    )

    data class RideSample(
        val speedKmh: Double,
        val distanceM: Int,
        val rideSeconds: Int,
        val elevGainM: Int,
        val batteryPct: Int,
        val gpsFix: Boolean,
        val lat: Double,
        val lon: Double,
    )

    fun crc16(data: ByteArray, len: Int = data.size): Int {
        var crc = 0xFFFF
        for (i in 0 until len) {
            crc = crc xor ((data[i].toInt() and 0xFF) shl 8)
            repeat(8) {
                crc = if (crc and 0x8000 != 0) ((crc shl 1) xor 0x1021) and 0xFFFF else (crc shl 1) and 0xFFFF
            }
        }
        return crc
    }

    fun crc32(data: ByteArray): Int {
        var crc = 0xFFFFFFFF.toInt()
        for (b in data) {
            crc = crc xor (b.toInt() and 0xFF)
            repeat(8) {
                crc = if (crc and 1 != 0) (crc ushr 1) xor 0xEDB88320.toInt() else crc ushr 1
            }
        }
        return crc.inv()
    }

    fun encode(type: Int, seq: Int, payload: ByteArray, flags: Int = 0): ByteArray {
        require(payload.size <= MAX_PAYLOAD)
        val out = ByteArray(HEADER_LEN + payload.size + 2)
        out[0] = MAGIC0.toByte()
        out[1] = MAGIC1.toByte()
        out[2] = VERSION.toByte()
        out[3] = type.toByte()
        out[4] = (seq and 0xFF).toByte()
        out[5] = ((seq shr 8) and 0xFF).toByte()
        out[6] = flags.toByte()
        out[7] = (payload.size and 0xFF).toByte()
        out[8] = ((payload.size shr 8) and 0xFF).toByte()
        payload.copyInto(out, HEADER_LEN)
        val crc = crc16(out, HEADER_LEN + payload.size)
        out[out.size - 2] = (crc and 0xFF).toByte()
        out[out.size - 1] = ((crc shr 8) and 0xFF).toByte()
        return out
    }

    fun decode(data: ByteArray): Frame? {
        if (data.size < HEADER_LEN + 2) return null
        if ((data[0].toInt() and 0xFF) != MAGIC0 || (data[1].toInt() and 0xFF) != MAGIC1) return null
        if ((data[2].toInt() and 0xFF) != VERSION) return null
        val len = (data[7].toInt() and 0xFF) or ((data[8].toInt() and 0xFF) shl 8)
        if (len > MAX_PAYLOAD || data.size < HEADER_LEN + len + 2) return null
        val expect = crc16(data, HEADER_LEN + len)
        val got = (data[HEADER_LEN + len].toInt() and 0xFF) or
            ((data[HEADER_LEN + len + 1].toInt() and 0xFF) shl 8)
        if (got != expect) return null
        return Frame(
            type = data[3].toInt() and 0xFF,
            seq = (data[4].toInt() and 0xFF) or ((data[5].toInt() and 0xFF) shl 8),
            flags = data[6].toInt() and 0xFF,
            payload = data.copyOfRange(HEADER_LEN, HEADER_LEN + len),
        )
    }

    fun u32(payload: ByteArray, offset: Int): Int {
        return (payload[offset].toInt() and 0xFF) or
            ((payload[offset + 1].toInt() and 0xFF) shl 8) or
            ((payload[offset + 2].toInt() and 0xFF) shl 16) or
            ((payload[offset + 3].toInt() and 0xFF) shl 24)
    }

    fun putU32(out: ByteArray, offset: Int, value: Int) {
        out[offset] = (value and 0xFF).toByte()
        out[offset + 1] = ((value shr 8) and 0xFF).toByte()
        out[offset + 2] = ((value shr 16) and 0xFF).toByte()
        out[offset + 3] = ((value shr 24) and 0xFF).toByte()
    }

    fun parseRide(payload: ByteArray): RideSample? {
        if (payload.size < 22) return null
        val speed = ((payload[0].toInt() and 0xFF) or ((payload[1].toInt() and 0xFF) shl 8)) / 10.0
        val dist = u32(payload, 2)
        val secs = u32(payload, 6)
        val elev = (payload[10].toInt() and 0xFF) or ((payload[11].toInt() and 0xFF) shl 8)
        val lat = u32(payload, 14) / 1e7
        val lon = u32(payload, 18) / 1e7
        return RideSample(
            speedKmh = speed,
            distanceM = dist,
            rideSeconds = secs,
            elevGainM = elev,
            batteryPct = payload[12].toInt() and 0xFF,
            gpsFix = (payload[13].toInt() and 0xFF) != 0,
            lat = lat,
            lon = lon,
        )
    }

    class Reassembler {
        private val buf = ArrayList<Byte>(512)

        fun push(bytes: ByteArray): List<Frame> {
            val frames = mutableListOf<Frame>()
            for (b in bytes) {
                if (buf.isEmpty()) {
                    if ((b.toInt() and 0xFF) != MAGIC0) continue
                    buf.add(b)
                    continue
                }
                if (buf.size == 1 && (b.toInt() and 0xFF) != MAGIC1) {
                    buf.clear()
                    if ((b.toInt() and 0xFF) == MAGIC0) buf.add(b)
                    continue
                }
                buf.add(b)
                if (buf.size >= HEADER_LEN) {
                    val len = (buf[7].toInt() and 0xFF) or ((buf[8].toInt() and 0xFF) shl 8)
                    if (len > MAX_PAYLOAD) {
                        buf.clear()
                        continue
                    }
                    val need = HEADER_LEN + len + 2
                    if (buf.size == need) {
                        val raw = ByteArray(need) { buf[it] }
                        buf.clear()
                        decode(raw)?.let { frames.add(it) }
                    } else if (buf.size > need) {
                        buf.clear()
                    }
                }
            }
            return frames
        }
    }
}
