package com.lanshare.discovery

import android.content.Context
import android.net.Uri
import android.net.nsd.NsdManager
import android.net.nsd.NsdServiceInfo
import android.os.Build
import android.os.Environment
import android.util.Log
import com.facebook.react.bridge.Arguments
import com.facebook.react.bridge.ReactApplicationContext
import java.io.File
import java.net.ServerSocket
import java.util.UUID

private const val TYPE = "_lanshare._tcp"
private const val PREFIX = "LANShare-"
private const val TAG = "Discovery"

private fun deviceId(context: Context): String {
  val prefs = context.getSharedPreferences("lanshare", Context.MODE_PRIVATE)
  return prefs.getString("id", null)
    ?: UUID.randomUUID().toString().take(8).also { prefs.edit().putString("id", it).apply() }
}

class DiscoveryModule(context: ReactApplicationContext) : NativeDiscoverySpec(context) {
  private val nsd = context.getSystemService(Context.NSD_SERVICE) as NsdManager
  private val myName = PREFIX + deviceId(context)

  private var socket: ServerSocket? = null
  private var registration: NsdManager.RegistrationListener? = null
  private var discovery: NsdManager.DiscoveryListener? = null

  // Older Android versions can resolve only one service at a time.
  private val queue = ArrayDeque<NsdServiceInfo>()
  private val present = mutableSetOf<String>()
  private var resolving = false

  override fun getName() = NAME

  @Synchronized
  override fun start(displayName: String, port: Double, role: String, advertise: Boolean, discover: Boolean) {
    stop()
    if (advertise) {
      val servicePort = port.toInt()
      val info = NsdServiceInfo().apply {
        serviceName = myName
        serviceType = TYPE
        this.port = servicePort
        setAttribute("name", displayName)
        setAttribute("role", role)
      }

      val register = object : NsdManager.RegistrationListener {
        override fun onServiceRegistered(s: NsdServiceInfo) {}
        override fun onServiceUnregistered(s: NsdServiceInfo) {}
        override fun onRegistrationFailed(s: NsdServiceInfo, code: Int) { Log.w(TAG, "register failed $code") }
        override fun onUnregistrationFailed(s: NsdServiceInfo, code: Int) {}
      }
      registration = register
      nsd.registerService(info, NsdManager.PROTOCOL_DNS_SD, register)
    }

    if (discover) {
      val listener = object : NsdManager.DiscoveryListener {
        override fun onDiscoveryStarted(type: String) {}
        override fun onDiscoveryStopped(type: String) {}
        override fun onStartDiscoveryFailed(type: String, code: Int) { Log.w(TAG, "discovery failed $code") }
        override fun onStopDiscoveryFailed(type: String, code: Int) {}
        override fun onServiceFound(service: NsdServiceInfo) = found(service)
        override fun onServiceLost(service: NsdServiceInfo) = lost(service)
      }
      discovery = listener
      nsd.discoverServices(TYPE, NsdManager.PROTOCOL_DNS_SD, listener)
    }
  }

  @Synchronized
  override fun stop() {
    registration?.let { runCatching { nsd.unregisterService(it) } }
    discovery?.let { runCatching { nsd.stopServiceDiscovery(it) } }
    registration = null
    discovery = null
    socket?.close()
    socket = null
    queue.clear()
    present.clear()
  }

  override fun invalidate() {
    stop()
    super.invalidate()
  }
  
  override fun openFile(uri: String): Double =
  reactApplicationContext.contentResolver
    .openFileDescriptor(Uri.parse(uri), "r")!!
    .detachFd().toDouble()

  override fun getDownloadDir(): String {
    val base = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R)
      Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS)
    else reactApplicationContext.getExternalFilesDir(null)
    return File(base, "LANShare").apply { mkdirs() }.absolutePath
  }
  
  override fun scanDownloads() {
    val paths = File(getDownloadDir()).listFiles()
      ?.filter { it.isFile && !it.name.endsWith(".part") }
      ?.map { it.absolutePath }?.toTypedArray() ?: return
    MediaScannerConnection.scanFile(reactApplicationContext, paths, null, null)
  }

  @Synchronized
  private fun found(service: NsdServiceInfo) {
    val name = service.serviceName
    if (name == myName || !name.startsWith(PREFIX)) return
    present.add(name)
    queue.add(service)
    resolveNext()
  }

  @Synchronized
  private fun lost(service: NsdServiceInfo) {
    if (!present.remove(service.serviceName)) return
    emitOnDeviceLost(Arguments.createMap().apply {
      putString("id", service.serviceName.removePrefix(PREFIX))
    })
  }

  @Synchronized
  private fun resolveNext() {
    if (resolving) return
    val next = queue.removeFirstOrNull() ?: return
    resolving = true
    nsd.resolveService(next, object : NsdManager.ResolveListener {
      override fun onResolveFailed(s: NsdServiceInfo, code: Int) = resolved(null)
      override fun onServiceResolved(s: NsdServiceInfo) = resolved(s)
    })
  }

  @Synchronized
  private fun resolved(info: NsdServiceInfo?) {
    resolving = false
    val address = info?.host?.hostAddress
    val peerRole = info?.attributes?.get("role")?.toString(Charsets.UTF_8)
    if (info != null && address != null && info.serviceName in present && peerRole != null && peerRole == "client") {
      val id = info.serviceName.removePrefix(PREFIX)
      emitOnDeviceFound(Arguments.createMap().apply {
        putString("id", id)
        putString("name", info.attributes["name"]?.toString(Charsets.UTF_8) ?: id)
        putString("host", address)
        putInt("port", info.port)
        putString("role", peerRole)
      })
    }
    resolveNext()
  }

  companion object {
    const val NAME = "NativeDiscovery"
  }
}