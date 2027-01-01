package dk.jakob.bikecomputer.link

interface BikeLink {
    val label: String
    fun connect()
    fun disconnect()
    fun send(frame: ByteArray)
    fun isConnected(): Boolean
}

interface LinkListener {
    fun onBytes(data: ByteArray)
    fun onState(connected: Boolean, message: String)
}
