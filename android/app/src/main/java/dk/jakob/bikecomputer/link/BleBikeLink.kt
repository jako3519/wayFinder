package dk.jakob.bikecomputer.link

import android.annotation.SuppressLint
import android.bluetooth.BluetoothAdapter
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothGatt
import android.bluetooth.BluetoothGattCallback
import android.bluetooth.BluetoothGattCharacteristic
import android.bluetooth.BluetoothGattDescriptor
import android.bluetooth.BluetoothManager
import android.bluetooth.BluetoothProfile
import android.bluetooth.le.ScanCallback
import android.bluetooth.le.ScanResult
import android.content.Context
import android.os.Build
import dk.jakob.bikecomputer.R
import dk.jakob.bikecomputer.protocol.BikeProtocol
import java.util.UUID

@SuppressLint("MissingPermission")
class BleBikeLink(
    private val context: Context,
    private val listener: LinkListener,
) : BikeLink {
    override val label: String = "BLE"
    private val adapter: BluetoothAdapter? =
        (context.getSystemService(Context.BLUETOOTH_SERVICE) as BluetoothManager).adapter
    private var gatt: BluetoothGatt? = null
    private var writeChar: BluetoothGattCharacteristic? = null
    @Volatile private var connected = false
    private val pendingWrites = ArrayDeque<ByteArray>()

    private val scanCallback = object : ScanCallback() {
        override fun onScanResult(callbackType: Int, result: ScanResult) {
            val name = result.device.name ?: result.scanRecord?.deviceName ?: ""
            val hasService = result.scanRecord?.serviceUuids?.any {
                it.uuid.toString().equals(BikeProtocol.SERVICE, ignoreCase = true)
            } == true
            if (name.contains("Wayfinder", ignoreCase = true) || hasService) {
                adapter?.bluetoothLeScanner?.stopScan(this)
                listener.onState(false, context.getString(R.string.ble_found, name.ifBlank { result.device.address }))
                gatt = result.device.connectGatt(context, false, gattCallback)
            }
        }

        override fun onScanFailed(errorCode: Int) {
            listener.onState(false, context.getString(R.string.ble_scan_failed, errorCode))
        }
    }

    private val gattCallback = object : BluetoothGattCallback() {
        override fun onConnectionStateChange(g: BluetoothGatt, status: Int, newState: Int) {
            if (newState == BluetoothProfile.STATE_CONNECTED) {
                listener.onState(false, context.getString(R.string.ble_discovering))
                g.requestMtu(185)
                g.discoverServices()
            } else if (newState == BluetoothProfile.STATE_DISCONNECTED) {
                connected = false
                listener.onState(false, context.getString(R.string.ble_closed))
            }
        }

        override fun onMtuChanged(g: BluetoothGatt, mtu: Int, status: Int) {
            g.discoverServices()
        }

        override fun onServicesDiscovered(g: BluetoothGatt, status: Int) {
            val svc = g.getService(UUID.fromString(BikeProtocol.SERVICE))
            if (svc == null) {
                listener.onState(false, context.getString(R.string.ble_no_service))
                return
            }
            writeChar = svc.getCharacteristic(UUID.fromString(BikeProtocol.ROUTE_DATA))
                ?: svc.getCharacteristic(UUID.fromString(BikeProtocol.ROUTE_CTRL))
            enableNotify(g, svc.getCharacteristic(UUID.fromString(BikeProtocol.ROUTE_STAT)))
            enableNotify(g, svc.getCharacteristic(UUID.fromString(BikeProtocol.RIDE)))
            connected = writeChar != null
            listener.onState(
                connected,
                context.getString(if (connected) R.string.ble_ready else R.string.ble_no_write),
            )
        }

        @Deprecated("Deprecated in Java")
        override fun onCharacteristicChanged(g: BluetoothGatt, characteristic: BluetoothGattCharacteristic) {
            characteristic.value?.let { listener.onBytes(it) }
        }

        override fun onCharacteristicChanged(
            g: BluetoothGatt,
            characteristic: BluetoothGattCharacteristic,
            value: ByteArray,
        ) {
            listener.onBytes(value)
        }

        override fun onCharacteristicWrite(
            g: BluetoothGatt,
            characteristic: BluetoothGattCharacteristic,
            status: Int,
        ) {
            flushWrite(g)
        }
    }

    override fun connect() {
        val scanner = adapter?.bluetoothLeScanner
        if (scanner == null) {
            listener.onState(false, context.getString(R.string.ble_off))
            return
        }
        listener.onState(false, context.getString(R.string.ble_scanning))
        scanner.startScan(scanCallback)
    }

    override fun disconnect() {
        try {
            adapter?.bluetoothLeScanner?.stopScan(scanCallback)
        } catch (_: Exception) {
        }
        gatt?.disconnect()
        gatt?.close()
        gatt = null
        connected = false
    }

    override fun send(frame: ByteArray) {
        synchronized(pendingWrites) { pendingWrites.add(frame) }
        gatt?.let { flushWrite(it) }
    }

    override fun isConnected(): Boolean = connected

    private fun flushWrite(g: BluetoothGatt) {
        val chr = writeChar ?: return
        val next = synchronized(pendingWrites) {
            if (pendingWrites.isEmpty()) null else pendingWrites.removeFirst()
        } ?: return
        if (Build.VERSION.SDK_INT >= 33) {
            g.writeCharacteristic(chr, next, BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT)
        } else {
            @Suppress("DEPRECATION")
            chr.value = next
            @Suppress("DEPRECATION")
            chr.writeType = BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT
            @Suppress("DEPRECATION")
            g.writeCharacteristic(chr)
        }
    }

    private fun enableNotify(g: BluetoothGatt, chr: BluetoothGattCharacteristic?) {
        if (chr == null) return
        g.setCharacteristicNotification(chr, true)
        val cccd = chr.getDescriptor(UUID.fromString("00002902-0000-1000-8000-00805f9b34fb")) ?: return
        if (Build.VERSION.SDK_INT >= 33) {
            g.writeDescriptor(cccd, BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE)
        } else {
            @Suppress("DEPRECATION")
            cccd.value = BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE
            @Suppress("DEPRECATION")
            g.writeDescriptor(cccd)
        }
    }

}
