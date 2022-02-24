import argparse
import functools
import logging
import os
import sys
import sys
import glob
import serial
# import enquiries
from time import sleep

def serial_ports():
    """ Lists serial port names

        :raises EnvironmentError:
            On unsupported or unknown platforms
        :returns:
            A list of the serial ports available on the system
    """
    if sys.platform.startswith('win'):
        ports = ['COM%s' % (i + 1) for i in range(256)]
    elif sys.platform.startswith('linux') or sys.platform.startswith('cygwin'):
        # this excludes your current terminal "/dev/tty"
        ports = glob.glob('/dev/tty[A-Za-z]*')
    elif sys.platform.startswith('darwin'):
        ports = glob.glob('/dev/tty.*')
    else:
        raise EnvironmentError('Unsupported platform')

    result = []
    for port in ports:
        try:
            s = serial.Serial(port)
            s.close()
            result.append(port)
        except (OSError, serial.SerialException):
            pass
    return result

ports = serial_ports()

if not ports:
  print('serial ports not found')
  exit()

if len(ports)>1:
  # ports = enquiries.choose('Choose one of these port: ', ports)
  pass
else:
  ports = ports[0]


sleep(5)
print('Open port: ',ports)
ser = serial.Serial(ports, 115200)
#check args
# if("-m" in sys.argv or "--monitor" in sys.argv):
# 	monitor = True
# else:
# 	monitor= False

while True:
  val = ser.readline()
  if val:
    try:
      print(str(val,'utf-8').strip('\r\n'))
    except :
      print('>',val)