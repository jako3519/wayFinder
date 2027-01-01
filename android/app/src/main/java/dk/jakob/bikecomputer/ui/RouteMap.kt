package dk.jakob.bikecomputer.ui

import android.graphics.Color
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.remember
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.viewinterop.AndroidView
import dk.jakob.bikecomputer.route.GeoPoint
import org.osmdroid.config.Configuration
import org.osmdroid.tileprovider.tilesource.TileSourceFactory
import org.osmdroid.util.BoundingBox
import org.osmdroid.util.GeoPoint as OsmPoint
import org.osmdroid.views.MapView
import org.osmdroid.views.overlay.Polyline

@Composable
fun RouteMap(
    route: List<GeoPoint>,
    rider: GeoPoint?,
    modifier: Modifier = Modifier,
) {
    val context = LocalContext.current
    val map = remember {
        Configuration.getInstance().userAgentValue = context.packageName
        Configuration.getInstance().load(context, context.getSharedPreferences("osmdroid", 0))
        MapView(context).apply {
            setTileSource(TileSourceFactory.MAPNIK)
            setMultiTouchControls(true)
            controller.setZoom(13.0)
            controller.setCenter(OsmPoint(56.1572, 10.2107))
        }
    }
    DisposableEffect(Unit) {
        map.onResume()
        onDispose { map.onPause() }
    }
    AndroidView(
        modifier = modifier,
        factory = { map },
        update = { view ->
            view.overlays.removeAll { it is Polyline }
            if (route.size >= 2) {
                val line = Polyline().apply {
                    outlinePaint.color = Color.YELLOW
                    outlinePaint.strokeWidth = 8f
                    setPoints(route.map { OsmPoint(it.lat, it.lon) })
                }
                view.overlays.add(line)
                val lats = route.map { it.lat }
                val lons = route.map { it.lon }
                view.zoomToBoundingBox(
                    BoundingBox(lats.max(), lons.max(), lats.min(), lons.min()),
                    false,
                    48,
                )
            }
            if (rider != null) {
                view.controller.setCenter(OsmPoint(rider.lat, rider.lon))
            }
            view.invalidate()
        },
    )
}
