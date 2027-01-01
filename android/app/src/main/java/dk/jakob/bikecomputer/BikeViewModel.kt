package dk.jakob.bikecomputer

import android.app.Application
import android.net.Uri
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import dk.jakob.bikecomputer.data.AppSettings
import dk.jakob.bikecomputer.data.SettingsStore
import dk.jakob.bikecomputer.link.BikeLink
import dk.jakob.bikecomputer.link.BleBikeLink
import dk.jakob.bikecomputer.link.LinkListener
import dk.jakob.bikecomputer.link.TcpBikeLink
import dk.jakob.bikecomputer.protocol.BikeProtocol
import dk.jakob.bikecomputer.route.GeoPoint
import dk.jakob.bikecomputer.route.Gpx
import dk.jakob.bikecomputer.route.PlannedRoute
import dk.jakob.bikecomputer.route.Planner
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import java.io.File

data class UiState(
    val status: String = "Ikke forbundet",
    val connected: Boolean = false,
    val settings: AppSettings = AppSettings(),
    val ride: BikeProtocol.RideSample? = null,
    val routePoints: List<GeoPoint> = emptyList(),
    val routeGpx: String = "",
    val routeKm: Double = 0.0,
    val planNotes: String = "",
    val busy: Boolean = false,
    val syncedRidePath: String = "",
    val log: String = "",
)

class BikeViewModel(app: Application) : AndroidViewModel(app), LinkListener {
    private val store = SettingsStore(app)
    private val _state = MutableStateFlow(UiState(settings = store.load()))
    val state: StateFlow<UiState> = _state

    private var link: BikeLink? = null
    private val reasm = BikeProtocol.Reassembler()
    private var seq = 1
    private val rideBuf = ArrayList<Byte>()
    private var rideExpected = 0
    private var rideName = "ride.gpx"
    private val ackLock = Object()
    @Volatile private var lastAckStatus: Int? = null
    @Volatile private var lastAckOffset: Int = 0

    fun updateSettings(s: AppSettings) {
        store.save(s)
        _state.value = _state.value.copy(settings = s)
    }

    fun connect() {
        disconnect()
        val s = _state.value.settings
        link = if (s.useTcp) {
            TcpBikeLink(s.tcpHost.trim(), s.tcpPort, this)
        } else {
            BleBikeLink(getApplication(), this)
        }
        _state.value = _state.value.copy(status = "Forbinder via ${link?.label}...")
        link?.connect()
    }

    fun disconnect() {
        link?.disconnect()
        link = null
        _state.value = _state.value.copy(connected = false, status = "Afbrudt")
    }

    fun importGpx(uri: Uri) {
        viewModelScope.launch {
            try {
                val text = withContext(Dispatchers.IO) {
                    getApplication<Application>().contentResolver.openInputStream(uri)
                        ?.bufferedReader()?.readText().orEmpty()
                }
                setRoute(text, "Importeret GPX")
            } catch (e: Exception) {
                _state.value = _state.value.copy(status = "Kunne ikke læse GPX: ${e.message}")
            }
        }
    }

    fun plan(prompt: String) {
        viewModelScope.launch {
            val s = _state.value.settings
            if (s.llmApiKey.isBlank()) {
                _state.value = _state.value.copy(status = "Indtast LLM API-nøgle under Indstillinger")
                return@launch
            }
            _state.value = _state.value.copy(busy = true, status = "Spørger sprogmodellen...")
            try {
                val planned = withContext(Dispatchers.IO) {
                    val req = Planner.askLlm(s.llmBaseUrl, s.llmApiKey, s.llmModel, prompt)
                    Planner.route(s.routingEngine, s.routingApiKey, req)
                }
                applyPlanned(planned)
            } catch (e: Exception) {
                _state.value = _state.value.copy(busy = false, status = "Planlægning fejlede: ${e.message}")
            }
        }
    }

    fun sendRoute() {
        val gpx = _state.value.routeGpx
        if (gpx.isBlank()) {
            _state.value = _state.value.copy(status = "Ingen rute at sende")
            return
        }
        viewModelScope.launch(Dispatchers.IO) {
            try {
                sendRouteBytes(gpx.toByteArray(Charsets.UTF_8))
                sendCtrl(BikeProtocol.CTRL_START_NAV)
                _state.value = _state.value.copy(status = "Rute sendt og navigation startet")
            } catch (e: Exception) {
                _state.value = _state.value.copy(status = "Kunne ikke sende rute: ${e.message}")
            }
        }
    }

    fun sendCtrl(cmd: Int) {
        val payload = byteArrayOf(cmd.toByte())
        link?.send(BikeProtocol.encode(BikeProtocol.CTRL, seq++, payload))
    }

    fun sendFields(layout: Int, slots: IntArray) {
        val payload = ByteArray(7)
        payload[0] = layout.toByte()
        for (i in 0 until 6) {
            payload[i + 1] = slots.getOrElse(i) { 0 }.toByte()
        }
        link?.send(BikeProtocol.encode(BikeProtocol.FIELDS, seq++, payload))
        _state.value = _state.value.copy(status = "Datafelter sendt til computeren")
    }

    fun syncRide() {
        rideBuf.clear()
        rideExpected = 0
        sendCtrl(BikeProtocol.CTRL_SYNC_RIDE)
        _state.value = _state.value.copy(status = "Henter seneste tur...")
    }

    override fun onBytes(data: ByteArray) {
        for (frame in reasm.push(data)) {
            handle(frame)
        }
    }

    override fun onState(connected: Boolean, message: String) {
        _state.value = _state.value.copy(connected = connected || (link?.isConnected() == true), status = message)
        if (connected) {
            sendCtrl(BikeProtocol.CTRL_WAKE)
        }
    }

    private fun handle(frame: BikeProtocol.Frame) {
        when (frame.type) {
            BikeProtocol.RIDE_DATA -> {
                BikeProtocol.parseRide(frame.payload)?.let {
                    _state.value = _state.value.copy(ride = it)
                }
            }
            BikeProtocol.ROUTE_ACK -> {
                if (frame.payload.isNotEmpty()) {
                    lastAckStatus = frame.payload[0].toInt() and 0xFF
                    lastAckOffset = if (frame.payload.size >= 5) BikeProtocol.u32(frame.payload, 1) else 0
                    synchronized(ackLock) { ackLock.notifyAll() }
                }
            }
            BikeProtocol.RIDE_BEGIN -> {
                if (frame.payload.size >= 9) {
                    rideExpected = BikeProtocol.u32(frame.payload, 0)
                    val nameLen = frame.payload[8].toInt() and 0xFF
                    if (frame.payload.size >= 9 + nameLen) {
                        rideName = String(frame.payload, 9, nameLen)
                    }
                    rideBuf.clear()
                }
            }
            BikeProtocol.RIDE_CHUNK -> {
                if (frame.payload.size > 4) {
                    for (i in 4 until frame.payload.size) rideBuf.add(frame.payload[i])
                }
            }
            BikeProtocol.RIDE_END -> {
                val bytes = ByteArray(rideBuf.size) { rideBuf[it] }
                val dir = File(getApplication<Application>().filesDir, "rides").apply { mkdirs() }
                val file = File(dir, rideName.ifBlank { "ride.gpx" })
                file.writeBytes(bytes)
                _state.value = _state.value.copy(
                    syncedRidePath = file.absolutePath,
                    status = "Tur gemt: ${file.name} (${bytes.size} bytes)",
                )
            }
            BikeProtocol.CTRL_ACK -> {
                if (frame.payload.size >= 2) {
                    _state.value = _state.value.copy(
                        log = "CTRL ${frame.payload[0].toInt() and 0xFF} status ${frame.payload[1].toInt() and 0xFF}",
                    )
                }
            }
        }
    }

    private fun setRoute(gpx: String, note: String) {
        val pts = Gpx.parsePoints(gpx)
        _state.value = _state.value.copy(
            routeGpx = gpx,
            routePoints = pts,
            routeKm = Gpx.lengthKm(pts),
            planNotes = note,
            status = "$note (${pts.size} punkter)",
        )
    }

    private fun applyPlanned(planned: PlannedRoute) {
        _state.value = _state.value.copy(
            busy = false,
            routeGpx = planned.gpx,
            routePoints = planned.points,
            routeKm = planned.distanceKm,
            planNotes = planned.notes,
            status = "Rute klar: %.1f km".format(planned.distanceKm),
        )
    }

    private fun sendRouteBytes(bytes: ByteArray) {
        val l = link ?: throw IllegalStateException("Ikke forbundet")
        val crc = BikeProtocol.crc32(bytes)
        val begin = ByteArray(13)
        BikeProtocol.putU32(begin, 0, 1)
        BikeProtocol.putU32(begin, 4, bytes.size)
        BikeProtocol.putU32(begin, 8, crc)
        begin[12] = BikeProtocol.FMT_GPX.toByte()
        sendAndWait(l, BikeProtocol.ROUTE_BEGIN, begin)

        var offset = 0
        val chunkMax = 360
        while (offset < bytes.size) {
            val n = minOf(chunkMax, bytes.size - offset)
            val payload = ByteArray(4 + n)
            BikeProtocol.putU32(payload, 0, offset)
            bytes.copyInto(payload, 4, offset, offset + n)
            sendAndWait(l, BikeProtocol.ROUTE_CHUNK, payload)
            offset += n
        }
        sendAndWait(l, BikeProtocol.ROUTE_END, ByteArray(0))
    }

    private fun sendAndWait(l: BikeLink, type: Int, payload: ByteArray) {
        lastAckStatus = null
        l.send(BikeProtocol.encode(type, seq++, payload))
        val deadline = System.currentTimeMillis() + 4000
        synchronized(ackLock) {
            while (lastAckStatus == null && System.currentTimeMillis() < deadline) {
                ackLock.wait(200)
            }
        }
        val status = lastAckStatus ?: throw IllegalStateException("Intet ACK fra computeren")
        if (status != 0) throw IllegalStateException("ACK status $status ved offset $lastAckOffset")
    }
}
