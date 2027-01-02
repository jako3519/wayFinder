package dk.jakob.bikecomputer

import android.Manifest
import android.content.Intent
import android.content.pm.PackageManager
import android.os.Build
import android.os.Bundle
import android.speech.RecognizerIntent
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.activity.viewModels
import androidx.appcompat.app.AppCompatActivity
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Switch
import androidx.compose.material3.Tab
import androidx.compose.material3.TabRow
import androidx.compose.material3.Text
import androidx.compose.material3.darkColorScheme
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import androidx.core.content.ContextCompat
import dk.jakob.bikecomputer.data.AppSettings
import dk.jakob.bikecomputer.protocol.BikeProtocol
import dk.jakob.bikecomputer.route.GeoPoint
import dk.jakob.bikecomputer.ui.RouteMap

class MainActivity : AppCompatActivity() {
    private val vm: BikeViewModel by viewModels()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        requestNeededPermissions()
        setContent {
            MaterialTheme(colorScheme = darkColorScheme(primary = Color(0xFFFFE600))) {
                BikeScreen(vm)
            }
        }
    }

    private fun requestNeededPermissions() {
        val needed = mutableListOf(
            Manifest.permission.ACCESS_FINE_LOCATION,
            Manifest.permission.RECORD_AUDIO,
        )
        if (Build.VERSION.SDK_INT >= 31) {
            needed += Manifest.permission.BLUETOOTH_SCAN
            needed += Manifest.permission.BLUETOOTH_CONNECT
        }
        val missing = needed.filter {
            ContextCompat.checkSelfPermission(this, it) != PackageManager.PERMISSION_GRANTED
        }
        if (missing.isNotEmpty()) {
            requestPermissions(missing.toTypedArray(), 7)
        }
    }
}

@Composable
private fun BikeScreen(vm: BikeViewModel) {
    val state by vm.state.collectAsState()
    var tab by remember { mutableIntStateOf(0) }
    val tabs = listOf(
        stringResource(R.string.tab_connect),
        stringResource(R.string.tab_ride),
        stringResource(R.string.tab_plan),
        stringResource(R.string.tab_route),
        stringResource(R.string.tab_settings),
    )
    Scaffold { pad ->
        Column(Modifier.fillMaxSize().padding(pad)) {
            Text(
                stringResource(R.string.app_name),
                modifier = Modifier.padding(start = 12.dp, top = 12.dp, end = 12.dp),
                style = MaterialTheme.typography.titleLarge,
            )
            Text(state.status, modifier = Modifier.padding(12.dp), style = MaterialTheme.typography.bodyMedium)
            TabRow(selectedTabIndex = tab) {
                tabs.forEachIndexed { i, title ->
                    Tab(
                        selected = tab == i,
                        onClick = { tab = i },
                        text = {
                            Text(
                                title,
                                maxLines = 1,
                                overflow = TextOverflow.Ellipsis,
                                style = MaterialTheme.typography.labelMedium,
                            )
                        },
                    )
                }
            }
            when (tab) {
                0 -> ConnectTab(state, vm)
                1 -> RideTab(state, vm)
                2 -> PlanTab(state, vm)
                3 -> RouteTab(state, vm)
                else -> SettingsTab(state.settings, vm)
            }
        }
    }
}

@Composable
private fun ConnectTab(state: UiState, vm: BikeViewModel) {
    var host by remember(state.settings.tcpHost) { mutableStateOf(state.settings.tcpHost) }
    var port by remember(state.settings.tcpPort) { mutableStateOf(state.settings.tcpPort.toString()) }
    var useTcp by remember(state.settings.useTcp) { mutableStateOf(state.settings.useTcp) }
    Column(Modifier.padding(16.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text(stringResource(R.string.tcp_simulator), modifier = Modifier.weight(1f))
            Switch(checked = useTcp, onCheckedChange = { useTcp = it })
        }
        OutlinedTextField(host, { host = it }, label = { Text(stringResource(R.string.pc_ip)) }, modifier = Modifier.fillMaxWidth())
        OutlinedTextField(port, { port = it }, label = { Text(stringResource(R.string.port)) }, modifier = Modifier.fillMaxWidth())
        Button(onClick = {
            vm.updateSettings(
                state.settings.copy(
                    tcpHost = host,
                    tcpPort = port.toIntOrNull() ?: 8765,
                    useTcp = useTcp,
                ),
            )
            vm.connect()
        }) { Text(stringResource(R.string.connect)) }
        Button(onClick = { vm.disconnect() }) { Text(stringResource(R.string.disconnect)) }
        Text(stringResource(R.string.connect_help))
    }
}

@Composable
private fun RideTab(state: UiState, vm: BikeViewModel) {
    val ride = state.ride
    val kmh = stringResource(R.string.unit_kmh)
    Column(Modifier.padding(16.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
        Text(
            stringResource(R.string.speed_fmt, ride?.let { "%.1f %s".format(it.speedKmh, kmh) } ?: "--"),
            style = MaterialTheme.typography.headlineMedium,
        )
        Text(stringResource(R.string.distance_fmt, ride?.let { "%.2f km".format(it.distanceM / 1000.0) } ?: "--"))
        Text(stringResource(R.string.time_fmt, ride?.rideSeconds ?: 0))
        Text(stringResource(R.string.climb_fmt, ride?.elevGainM ?: 0))
        Text(stringResource(R.string.battery_fmt, ride?.batteryPct?.toString() ?: "--"))
        Text(
            stringResource(
                R.string.gps_fmt,
                if (ride?.gpsFix == true) stringResource(R.string.gps_fix) else stringResource(R.string.gps_none),
            ),
        )
        Text(stringResource(R.string.position_fmt, ride?.let { "%.5f, %.5f".format(it.lat, it.lon) } ?: "--"))
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Button(onClick = { vm.sendCtrl(BikeProtocol.CTRL_START_RIDE) }) { Text(stringResource(R.string.start)) }
            Button(onClick = { vm.sendCtrl(BikeProtocol.CTRL_PAUSE_RIDE) }) { Text(stringResource(R.string.pause)) }
            Button(onClick = { vm.sendCtrl(BikeProtocol.CTRL_STOP_RIDE) }) { Text(stringResource(R.string.stop)) }
        }
        Button(onClick = { vm.sendCtrl(BikeProtocol.CTRL_LAP) }) { Text(stringResource(R.string.lap)) }
        Button(onClick = { vm.syncRide() }) { Text(stringResource(R.string.sync_ride)) }
        if (state.syncedRidePath.isNotBlank()) {
            Text(stringResource(R.string.saved_fmt, state.syncedRidePath))
        }
        val rider = ride?.takeIf { it.gpsFix }?.let { GeoPoint(it.lat, it.lon) }
        RouteMap(state.routePoints, rider, Modifier.fillMaxWidth().height(240.dp))
    }
}

@Composable
private fun PlanTab(state: UiState, vm: BikeViewModel) {
    val defaultPrompt = stringResource(R.string.plan_prompt_default)
    var prompt by remember(defaultPrompt) { mutableStateOf(defaultPrompt) }
    val speech = rememberLauncherForActivityResult(ActivityResultContracts.StartActivityForResult()) { result ->
        val said = result.data?.getStringArrayListExtra(RecognizerIntent.EXTRA_RESULTS)?.firstOrNull()
        if (!said.isNullOrBlank()) prompt = said
    }
    Column(
        Modifier.padding(16.dp).verticalScroll(rememberScrollState()),
        verticalArrangement = Arrangement.spacedBy(10.dp),
    ) {
        OutlinedTextField(
            prompt,
            { prompt = it },
            label = { Text(stringResource(R.string.describe_ride)) },
            modifier = Modifier.fillMaxWidth().height(140.dp),
        )
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Button(onClick = {
                val intent = Intent(RecognizerIntent.ACTION_RECOGNIZE_SPEECH).apply {
                    putExtra(RecognizerIntent.EXTRA_LANGUAGE_MODEL, RecognizerIntent.LANGUAGE_MODEL_FREE_FORM)
                    putExtra(RecognizerIntent.EXTRA_LANGUAGE, LocaleHelper.speechLocale(state.settings.language))
                }
                speech.launch(intent)
            }) { Text(stringResource(R.string.speak)) }
            Button(onClick = { vm.plan(prompt) }, enabled = !state.busy) { Text(stringResource(R.string.plan_ride)) }
        }
        if (state.planNotes.isNotBlank()) Text(state.planNotes)
        if (state.routeKm > 0) Text(stringResource(R.string.length_fmt, state.routeKm))
        RouteMap(state.routePoints, null, Modifier.fillMaxWidth().height(280.dp))
        Button(onClick = { vm.sendRoute() }, enabled = state.connected && state.routeGpx.isNotBlank()) {
            Text(stringResource(R.string.send_route))
        }
    }
}

@Composable
private fun RouteTab(state: UiState, vm: BikeViewModel) {
    val picker = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null) vm.importGpx(uri)
    }
    Column(Modifier.padding(16.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
        Button(onClick = { picker.launch(arrayOf("application/gpx+xml", "application/xml", "text/xml", "*/*")) }) {
            Text(stringResource(R.string.import_gpx))
        }
        Text(stringResource(R.string.route_points_fmt, state.routePoints.size, state.routeKm))
        RouteMap(state.routePoints, null, Modifier.fillMaxWidth().height(280.dp))
        Button(onClick = { vm.sendRoute() }, enabled = state.connected && state.routeGpx.isNotBlank()) {
            Text(stringResource(R.string.send_route))
        }
    }
}

@Composable
private fun SettingsTab(settings: AppSettings, vm: BikeViewModel) {
    var llmUrl by remember(settings.llmBaseUrl) { mutableStateOf(settings.llmBaseUrl) }
    var llmKey by remember(settings.llmApiKey) { mutableStateOf(settings.llmApiKey) }
    var model by remember(settings.llmModel) { mutableStateOf(settings.llmModel) }
    var engine by remember(settings.routingEngine) { mutableStateOf(settings.routingEngine) }
    var routeKey by remember(settings.routingApiKey) { mutableStateOf(settings.routingApiKey) }
    var layout by remember { mutableIntStateOf(6) }
    var slots by remember { mutableStateOf(intArrayOf(0, 1, 2, 3, 4, 5)) }
    val fieldNames = listOf(
        stringResource(R.string.field_speed),
        stringResource(R.string.field_hr),
        stringResource(R.string.field_power),
        stringResource(R.string.field_cadence),
        stringResource(R.string.field_distance),
        stringResource(R.string.field_time),
        stringResource(R.string.field_avg),
        stringResource(R.string.field_elev),
        stringResource(R.string.field_clock),
        stringResource(R.string.field_lap),
        stringResource(R.string.field_turn),
        stringResource(R.string.field_remain),
    )
    val connected = vm.state.collectAsState().value.connected
    Column(
        Modifier.padding(16.dp).verticalScroll(rememberScrollState()),
        verticalArrangement = Arrangement.spacedBy(8.dp),
    ) {
        Text(stringResource(R.string.language))
        Row(
            Modifier.horizontalScroll(rememberScrollState()),
            horizontalArrangement = Arrangement.spacedBy(8.dp),
        ) {
            listOf(
                LocaleHelper.SYSTEM to stringResource(R.string.language_system),
                LocaleHelper.DA to stringResource(R.string.language_da),
                LocaleHelper.EN to stringResource(R.string.language_en),
            ).forEach { (id, label) ->
                Button(onClick = { vm.setLanguage(id) }) {
                    Text(if (settings.language == id) "[$label]" else label, maxLines = 1)
                }
            }
        }
        Text(stringResource(R.string.device_fields))
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            listOf(1, 2, 4, 6).forEach { n ->
                Button(onClick = { layout = n }) { Text(if (layout == n) "[$n]" else "$n") }
            }
        }
        slots.forEachIndexed { index, value ->
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                Text(stringResource(R.string.field_n, index + 1), modifier = Modifier.weight(1f))
                Button(onClick = {
                    val next = slots.copyOf()
                    next[index] = (value + 1) % fieldNames.size
                    slots = next
                }) { Text(fieldNames[value]) }
            }
        }
        Button(onClick = { vm.sendFields(layout, slots) }, enabled = connected) {
            Text(stringResource(R.string.send_fields))
        }
        Text(stringResource(R.string.keys_local))
        OutlinedTextField(llmUrl, { llmUrl = it }, label = { Text(stringResource(R.string.llm_url)) }, modifier = Modifier.fillMaxWidth())
        OutlinedTextField(llmKey, { llmKey = it }, label = { Text(stringResource(R.string.llm_key)) }, modifier = Modifier.fillMaxWidth())
        OutlinedTextField(model, { model = it }, label = { Text(stringResource(R.string.model)) }, modifier = Modifier.fillMaxWidth())
        OutlinedTextField(engine, { engine = it }, label = { Text(stringResource(R.string.routing_engine)) }, modifier = Modifier.fillMaxWidth())
        OutlinedTextField(routeKey, { routeKey = it }, label = { Text(stringResource(R.string.routing_key)) }, modifier = Modifier.fillMaxWidth())
        Button(onClick = {
            vm.updateSettings(
                settings.copy(
                    llmBaseUrl = llmUrl.trim(),
                    llmApiKey = llmKey.trim(),
                    llmModel = model.trim(),
                    routingEngine = engine.trim().lowercase(),
                    routingApiKey = routeKey.trim(),
                ),
            )
        }) { Text(stringResource(R.string.save)) }
        Text(stringResource(R.string.routing_help))
    }
}
