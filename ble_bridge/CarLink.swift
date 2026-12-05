// CarLink: Bluetooth bridge between the Mac and the miniAuto car's "Hiwonder" radio.
//
// The car's Bluetooth module is a serial link (service FFE0, characteristic FFE1,
// 9600 baud on the car side). This app keeps that link open and offers it to the
// control panel as a plain TCP socket on 127.0.0.1:8766 (this Mac only):
//   bytes from the socket  -> written to the car
//   reports from the car   -> sent to the socket
// It reconnects by itself if the car goes out of range or is switched off.
// One client at a time; a new client replaces the old one.
//
// Why an app and not Python: macOS only lets an app with a Bluetooth usage
// description in its Info.plist use Bluetooth. Build with ./build.sh.
import CoreBluetooth
import Foundation
import Network

let carName = "Hiwonder"
let serviceUUID = CBUUID(string: "FFE0")
let charUUID = CBUUID(string: "FFE1")
let port: NWEndpoint.Port = 8766

func log(_ s: String) {
  let f = DateFormatter(); f.dateFormat = "HH:mm:ss"
  print("\(f.string(from: Date())) \(s)"); fflush(stdout)
}

final class Bridge: NSObject, CBCentralManagerDelegate, CBPeripheralDelegate {
  var central: CBCentralManager!
  var car: CBPeripheral?
  var link: CBCharacteristic?
  var client: NWConnection?
  var listener: NWListener!

  override init() {
    super.init()
    central = CBCentralManager(delegate: self, queue: .main)
    let params = NWParameters.tcp
    params.requiredLocalEndpoint = NWEndpoint.hostPort(host: "127.0.0.1", port: port)
    params.allowLocalEndpointReuse = true
    listener = try! NWListener(using: params)
    listener.newConnectionHandler = { [weak self] c in self?.accept(c) }
    listener.start(queue: .main)
    log("listening on 127.0.0.1:\(port)")
  }

  // MARK: socket side
  func accept(_ c: NWConnection) {
    client?.cancel()
    client = c
    c.start(queue: .main)
    log("panel connected")
    receive(c)
  }

  func receive(_ c: NWConnection) {
    c.receive(minimumIncompleteLength: 1, maximumLength: 512) { [weak self] data, _, done, err in
      guard let self = self else { return }
      if let d = data, !d.isEmpty { self.toCar(d) }
      if done || err != nil {
        if self.client === c { self.client = nil; log("panel disconnected") }
        c.cancel()
        return
      }
      self.receive(c)
    }
  }

  func toCar(_ d: Data) {
    guard let car = car, let link = link, car.state == .connected else { return }
    var i = 0
    while i < d.count {  // BLE packets: 20 bytes at most
      let chunk = d.subdata(in: i..<min(i + 20, d.count))
      car.writeValue(chunk, for: link, type: .withResponse)  // this radio drops unconfirmed writes
      i += 20
    }
  }

  // MARK: Bluetooth side
  func centralManagerDidUpdateState(_ c: CBCentralManager) {
    log("bluetooth state \(c.state.rawValue)")
    if c.state == .poweredOn { scan() }
  }

  func scan() {
    link = nil
    central.scanForPeripherals(withServices: nil)
    log("looking for \(carName)")
  }

  func centralManager(_ c: CBCentralManager, didDiscover p: CBPeripheral, advertisementData a: [String: Any], rssi: NSNumber) {
    let name = p.name ?? (a[CBAdvertisementDataLocalNameKey] as? String)
    guard name == carName else { return }
    c.stopScan()
    car = p
    p.delegate = self
    log("found \(carName) (rssi \(rssi)), connecting")
    c.connect(p)
  }

  func centralManager(_ c: CBCentralManager, didConnect p: CBPeripheral) {
    log("connected to car")
    p.discoverServices([serviceUUID])
  }

  func centralManager(_ c: CBCentralManager, didFailToConnect p: CBPeripheral, error: Error?) {
    log("connect failed, retrying")
    scan()
  }

  func centralManager(_ c: CBCentralManager, didDisconnectPeripheral p: CBPeripheral, error: Error?) {
    log("car disconnected, looking again")
    scan()
  }

  func peripheral(_ p: CBPeripheral, didDiscoverServices error: Error?) {
    for s in p.services ?? [] where s.uuid == serviceUUID { p.discoverCharacteristics([charUUID], for: s) }
  }

  func peripheral(_ p: CBPeripheral, didDiscoverCharacteristicsFor s: CBService, error: Error?) {
    guard let ch = s.characteristics?.first(where: { $0.uuid == charUUID }) else { return }
    link = ch
    p.setNotifyValue(true, for: ch)
    log("car link ready")
  }

  func peripheral(_ p: CBPeripheral, didUpdateValueFor ch: CBCharacteristic, error: Error?) {
    guard let d = ch.value, let c = client else { return }
    c.send(content: d, completion: .idempotent)
  }
}

let bridge = Bridge()
RunLoop.main.run()
