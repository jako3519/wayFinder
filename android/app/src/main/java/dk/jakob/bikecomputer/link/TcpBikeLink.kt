package dk.jakob.bikecomputer.link

import android.content.Context
import dk.jakob.bikecomputer.R
import java.net.InetSocketAddress
import java.net.Socket
import kotlin.concurrent.thread

class TcpBikeLink(
    private val context: Context,
    private val host: String,
    private val port: Int,
    private val listener: LinkListener,
) : BikeLink {
    override val label: String = "TCP $host:$port"
    @Volatile private var socket: Socket? = null
    @Volatile private var running = false

    override fun connect() {
        disconnect()
        running = true
        thread(name = "bike-tcp", isDaemon = true) {
            try {
                val s = Socket()
                s.connect(InetSocketAddress(host, port), 5000)
                s.tcpNoDelay = true
                socket = s
                listener.onState(true, context.getString(R.string.tcp_connected, host, port))
                val buf = ByteArray(1024)
                val input = s.getInputStream()
                while (running) {
                    val n = input.read(buf)
                    if (n < 0) break
                    if (n > 0) listener.onBytes(buf.copyOf(n))
                }
            } catch (e: Exception) {
                listener.onState(false, context.getString(R.string.tcp_error, e.message ?: ""))
            } finally {
                listener.onState(false, context.getString(R.string.tcp_closed))
                closeSocket()
            }
        }
    }

    override fun disconnect() {
        running = false
        closeSocket()
    }

    override fun send(frame: ByteArray) {
        val s = socket ?: return
        synchronized(s) {
            s.getOutputStream().write(frame)
            s.getOutputStream().flush()
        }
    }

    override fun isConnected(): Boolean = socket?.isConnected == true && socket?.isClosed == false

    private fun closeSocket() {
        try {
            socket?.close()
        } catch (_: Exception) {
        }
        socket = null
    }
}
