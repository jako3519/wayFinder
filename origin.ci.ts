import { origin } from "@origin/ci";

origin({
  on: { pull_request: true, push: { branches: ["main"] } },
  jobs: {
    simulator: {
      inputs: [
        "CMakeLists.txt",
        "components/**",
        "sim/**",
        "tests/**",
        "data/aarhus.gpx",
        "data/roads.txt",
        "tiles/**",
        "scripts/tcp_client.py",
      ],
      steps: [
        "sudo apt-get update && sudo apt-get install -y cmake libsdl2-dev python3",
        "cmake -S . -B build -DCMAKE_BUILD_TYPE=Release",
        "cmake --build build -j",
        "./build/bike_tests data/aarhus.gpx",
        "mkdir -p /tmp/shots rides",
        "./build/bike_sim --headless --gpx data/aarhus.gpx --speed 12 --tiles tiles --rides rides --screenshot-dir /tmp/shots --frames 250",
        "test -s /tmp/shots/ride.ppm",
        "test -s /tmp/shots/nav.ppm",
        "test -s /tmp/shots/sensors.ppm",
        "test -s /tmp/shots/settings.ppm",
      ],
      timeout: "20m",
    },
    firmware: {
      inputs: ["firmware/**", "components/**"],
      capabilities: ["docker"],
      image: "docker:27-dind",
      steps: [
        "docker pull espressif/idf:release-v5.5",
        "docker run --rm -v /workspace:/project -w /project/firmware espressif/idf:release-v5.5 idf.py build",
      ],
      timeout: "45m",
    },
    android: {
      inputs: ["android/**"],
      outputs: ["android/app/build/outputs/apk/debug/app-debug.apk"],
      steps: [
        [
          "set -eu",
          "sudo apt-get update && sudo apt-get install -y openjdk-21-jdk-headless unzip curl",
          "export JAVA_HOME=/usr/lib/jvm/java-21-openjdk-amd64",
          "export ANDROID_HOME=/tmp/android-sdk",
          "mkdir -p \"$ANDROID_HOME/cmdline-tools\"",
          "curl -fsSL -o /tmp/cmdtools.zip https://dl.google.com/android/repository/commandlinetools-linux-11076708_latest.zip",
          "rm -rf /tmp/cmdtools && unzip -q /tmp/cmdtools.zip -d /tmp/cmdtools",
          "mv /tmp/cmdtools/cmdline-tools \"$ANDROID_HOME/cmdline-tools/latest\"",
          "yes | \"$ANDROID_HOME/cmdline-tools/latest/bin/sdkmanager\" --sdk_root=\"$ANDROID_HOME\" 'platforms;android-35' 'build-tools;35.0.0' 'build-tools;34.0.0' 'platform-tools'",
          "printf 'sdk.dir=/tmp/android-sdk\\n' > android/local.properties",
          "cd android && ./gradlew :app:testDebugUnitTest :app:assembleDebug --no-daemon",
          "test -s app/build/outputs/apk/debug/app-debug.apk",
          "ls -l app/build/outputs/apk/debug/app-debug.apk",
        ].join("\n"),
      ],
      timeout: "30m",
    },
  },
});
