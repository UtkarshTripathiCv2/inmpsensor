import socket
import json
from vosk import Model, KaldiRecognizer

# Paste the IP printed in your ESP32 Serial Monitor here:
ESP32_IP = "10.74.218.249"
ESP32_PORT = 5005

print("Loading Vosk speech-to-text model...")
model = Model(model_name="vosk-model-small-en-us-0.15")
rec = KaldiRecognizer(model, 16000)

sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
print(f"Connecting to ESP32 at {ESP32_IP}:{ESP32_PORT}...")
sock.connect((ESP32_IP, ESP32_PORT))
print("Connected! Listening for 'hello' or 'bye'...")

try:
    while True:
        audio_data = sock.recv(2048)
        if not audio_data:
            print("ESP32 closed connection.")
            break

        if rec.AcceptWaveform(audio_data):
            result = json.loads(rec.Result())
            text = result.get("text", "")
            if text:
                print(f"Heard: {text}")
        else:
            partial = json.loads(rec.PartialResult())
            text = partial.get("partial", "")

        words = text.lower().split()

        if "hello" in words:
            print(">>> Matched 'hello'! Turning LED ON & playing reply...")
            sock.sendall(b"HELLO\n")
            rec.Reset()

        elif "bye" in words or "by" in words or "buy" in words:
            print(">>> Matched 'bye'! Turning LED OFF...")
            sock.sendall(b"BYE\n")
            rec.Reset()

except KeyboardInterrupt:
    print("\nStopped by user.")
finally:
    sock.close()
