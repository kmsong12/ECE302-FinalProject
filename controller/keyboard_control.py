import serial
import time
from pynput import keyboard
from threading import Lock, Event

# Configuration
PORT = "COM7"
BAUD = 115200
SEND_INTERVAL = 0.05  # 50 ms

# Keyboard state
pressed = set()
lock = Lock()
stop_event = Event()


def on_press(key):
    if key == keyboard.Key.esc:
        stop_event.set()
        return False

    try:
        with lock:
            pressed.add(key.char.lower())
    except (AttributeError, TypeError):
        pass


def on_release(key):
    try:
        with lock:
            pressed.discard(key.char.lower())
    except (AttributeError, TypeError):
        pass


def get_motion():
    with lock:
        keys = pressed.copy()

    # +X forward, +Y left, +rot CCW
    vx = int("w" in keys) - int("s" in keys)
    vy = int("d" in keys) - int("a" in keys)
    rot = int("e" in keys) - int("q" in keys)

    # Stop override
    if "x" in keys:
        return 0, 0, 0

    return vx, vy, rot


def main():
    ser = serial.Serial(PORT, BAUD, write_timeout=0.1)

    listener = keyboard.Listener(
        on_press=on_press,
        on_release=on_release
    )

    print(f"Connected to {PORT}")
    print("WASD: Translation | QE: Rotation")
    print("X: Stop | ESC: Exit")

    listener.start()

    try:
        while not stop_event.is_set() and listener.is_alive():

            vx, vy, rot = get_motion()

            command = f"move {vx} {vy} {rot}\n"

            ser.write(command.encode("ascii"))

            print(command.strip().ljust(20), end="\r")

            time.sleep(SEND_INTERVAL)

    except KeyboardInterrupt:
        pass

    finally:
        try:
            ser.write(b"move 0 0 0\n")
        finally:
            listener.stop()
            ser.close()

        print("\nController disconnected.")


if __name__ == "__main__":
    main()