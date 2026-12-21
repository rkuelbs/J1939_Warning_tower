"""Exercise the actual python-can virtual transport without physical transmission."""
import can
from tools.j1939_simulator import messages

with can.Bus(interface="virtual", channel="bench") as rx, can.Bus(
        interface="virtual", channel="bench") as tx:
    for command, expected in [("1800", "4038"), ("0", "0000"), ("na", "ffff"),
                              ("error", "00fe"), ("reserved", "00fb")]:
        for frame in messages(command, 7, 80, 360):
            tx.send(frame)
        speed = rx.recv(.2)
        assert speed.is_extended_id and speed.arbitration_id == 0x0CF00407
        assert speed.data[3:5].hex() == expected
        assert rx.recv(.2).data[0] == 120
        assert rx.recv(.2).data[3] == 90
    assert len(list(messages("no-rpm", 0, 80, 360))) == 2
    assert not list(messages("loss", 0, 80, 360))
print("PASS virtual CAN")
