# VYRA Sync (Flutter Android App)

Native Android app connecting directly to **VYRA Core** (`ws://192.168.4.1/ws` & `http://192.168.4.1/api/status`) over local Wi-Fi without internet or cloud dependencies.

## Build & Install on Android
1. Install Flutter SDK (3.19+) and Android Studio / platform-tools (`adb`).
2. From `f:\Vscc\VYRA\mobile\vyra_sync`:
   ```powershell
   flutter create . --platforms=android
   flutter pub get
   flutter run
   ```
   *(Or `flutter build apk --release` to generate `build/app/outputs/flutter-apk/app-release.apk`.)*
