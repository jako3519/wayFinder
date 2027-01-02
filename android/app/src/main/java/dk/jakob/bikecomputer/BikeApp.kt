package dk.jakob.bikecomputer

import android.app.Application

class BikeApp : Application() {
    override fun onCreate() {
        super.onCreate()
        LocaleHelper.apply(LocaleHelper.load(this))
    }
}
