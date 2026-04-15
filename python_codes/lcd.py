# Capstone 2
# Thomas Joswiak
# LCD Display GUI

import sys
import os                                       # Used for running program from SSH
import subprocess                               # Used to run test data generator as subprocess
from collections import deque                   # Fixed-length queue for storing recent data points

from PyQt6 import QtWidgets, QtCore             # PyQt6 for GUI components 
import pyqtgraph as pg                          # PyQtGraph for real-time plotting

# GUI window class
class BatteryMonitor(QtWidgets.QMainWindow):
    
    def __init__(self):
        super().__init__()

        # Set window title and size
        self.setWindowTitle("UPS Battery Monitor")
        self.resize(800, 480)
        
        # Stacked widget for multiple pages
        self.stack = QtWidgets.QStackedWidget()
        
        # Set main window to stacked widget
        self.setCentralWidget(self.stack)
        
        # 120 data points for 2 minutes at 1 second intervals
        self.power_data = deque(maxlen=120)
        
        # 3600 data points for 1 hour at 1 second intervals
        self.charge_data = deque(maxlen=3600)
        
        # Create dashboard page
        dashboard = QtWidgets.QWidget()
        layout = QtWidgets.QVBoxLayout()
        
        # Create labels for battery measurements and status     
        self.power_label = QtWidgets.QLabel("Battery Power: -- W")
        self.charge_label = QtWidgets.QLabel("Battery Charge: -- %")
        self.time_label = QtWidgets.QLabel("Discharge Time: --:--")
        self.source_label = QtWidgets.QLabel("Power Source: --")
        self.health_label = QtWidgets.QLabel("Battery Health: --")
        
        # Battery measurement font settings
        font = self.power_label.font()
        font.setPointSize(16)
        
        # Status Font Settings
        status_font = self.source_label.font()
        status_font.setPointSize(18)
        self.source_label.setFont(status_font)
        self.health_label.setFont(status_font)
        
        # Add labels to layout
        for label in [self.power_label, self.charge_label, self.time_label,
                      self.source_label, self.health_label]:
            label.setFont(font)
            layout.addWidget(label)
        
        # Buttons for power and charge plots
        power_btn = QtWidgets.QPushButton("View Power Plot")
        charge_btn = QtWidgets.QPushButton("View Charge Plot")
        
        # Button sizes
        power_btn.setFixedHeight(50)
        charge_btn.setFixedHeight(50)
        
        # Button click event to switch pages
        power_btn.clicked.connect(lambda: self.stack.setCurrentIndex(1))
        charge_btn.clicked.connect(lambda: self.stack.setCurrentIndex(2))
        
        # Add buttons to layout
        layout.addWidget(power_btn)
        layout.addWidget(charge_btn)
    
        # Set dashboard layout and add to stack
        dashboard.setLayout(layout)
        self.stack.addWidget(dashboard)
        
        # Power page 
        power_page = QtWidgets.QWidget()
        power_layout = QtWidgets.QVBoxLayout()
        
        # Power plot setup (only most recent min of data)
        self.power_plot = pg.PlotWidget()
        self.power_plot.setLabel("left", 'Power', units='W') 
        self.power_plot.setLabel("bottom", 'Time', units='s')
        self.power_plot.setXRange(-60, 0)
        self.power_plot.enableAutoRange('x', enable=False)
        self.power_curve = self.power_plot.plot()
        
        # Power page back btn
        back_btn = QtWidgets.QPushButton("Back") 
        back_btn.setFixedHeight(50)
        back_btn.clicked.connect(lambda: self.stack.setCurrentIndex(0))
        
        # Power page layout
        power_layout.addWidget(self.power_plot) 
        power_layout.addWidget(back_btn)
        power_page.setLayout(power_layout)
        self.stack.addWidget(power_page)
        
        # Charge page
        charge_page = QtWidgets.QWidget()
        charge_layout = QtWidgets.QVBoxLayout()
        
        # Charge plot setup (full hour of data)
        self.charge_plot = pg.PlotWidget()
        self.charge_plot.setLabel("left", 'Charge', units='%')
        self.charge_curve = self.charge_plot.plot()
        self.charge_plot.setYRange(0, 100)
        
        # Charge page back btn
        back_btn2 = QtWidgets.QPushButton("Back")
        back_btn2.setFixedHeight(50)
        back_btn2.clicked.connect(lambda: self.stack.setCurrentIndex(0))
        
        # Charge page layout
        charge_layout.addWidget(self.charge_plot)
        charge_layout.addWidget(back_btn2)
        charge_page.setLayout(charge_layout)
        self.stack.addWidget(charge_page)
           
        # Start test data process (for SSH compatibility)
        script_dir = os.path.dirname(os.path.abspath(__file__))
        self.process = subprocess.Popen(
            [os.path.join(script_dir, "lcd_thread")],
            stdout=subprocess.PIPE,
            text=True)

        #Create timer to read data every second
        self.timer = QtCore.QTimer()
        self.timer.timeout.connect(self.read_data)
        self.timer.start(1000)
    
        # Used to update charge label every 5sec
        self.charge_counter = 0
        
    # Power source status update (PRIMARY=green, BATTERY=orange, FAULT=red)
    def power_source(self, source):
        if source == "primary":
            self.source_label.setText("Power Source: PRIMARY")
            self.source_label.setStyleSheet(
                "background-color: green; color: black; padding: 5px;")
        elif source == "battery":
            self.source_label.setText("Power Source: BATTERY")
            self.source_label.setStyleSheet(
                "background-color: orange; color: black; padding: 5px;")
        elif source == "fault":
            self.source_label.setText("Power Source: FAULT")
            self.source_label.setStyleSheet(
                "background-color: red; color: black; padding: 5px;")
    
    # Battery health status update based on voltage (HEALTHY=green, WARNING=yellow, CRITICAL=orange, FAULT=red)
    # Determined by measured battery voltage 
    def battery_health(self, voltage):
        if voltage > 12.6:
            status = "HEALTHY"
            color = "green"
        elif voltage > 12.2:
            status = "WARNING"
            color = "yellow"
        elif voltage > 11.8:
            status = "CRITICAL"
            color = "orange"
        else:
            status = "FAULT"
            color = "red"
            
        self.health_label.setText(f"Battery Health: {status}")
        self.health_label.setStyleSheet(
            f"background-color: {color}; color: black; padding: 5px;")
            
    # Read data from subprocess and update labels and plots
    def read_data(self):
        
        # Reads one line of output
        line = self.process.stdout.readline()
    
        if not line:
            return
        try:
            # Splits line into different data variables
            power, charge, time_left, voltage, source = line.strip().split(",")
        
            power = float(power)
            charge = float(charge)
            time_left = int(time_left)
            voltage = float(voltage)
            
            # Update power source and battery health status
            self.power_source(source)
            self.battery_health(voltage)
                  
            # Power update
            self.power_label.setText(f"Battery Power: {power:.1f} W")
            self.power_data.append(power)
            
            # Time axis for power plot (last 60 seconds)
            x = list(range(-len(self.power_data)+1, 1))
            self.power_curve.setData(x, list(self.power_data))
            
            # Charge plot update
            self.charge_data.append(charge)
            self.charge_curve.setData(list(self.charge_data))
                 
            # Count secs to update charge label every 5secs     
            self.charge_counter += 1
            if self.charge_counter >= 5:
                
                # Charge update
                self.charge_label.setText(f"Battery Charge: {charge:.1f} %")

                # If time left is more than 1hr, show time in hr:min
                # If time left is less than 1hr, show time in min:sec
                if time_left >= 3600:
                    hours = time_left // 3600
                    mins = (time_left % 3600) // 60
                    time_str = f"{hours}hrs {mins:02d}mins"
                else:
                    mins = time_left // 60
                    secs = time_left % 60
                    time_str = f"{mins}mins {secs:02d}secs"
            
                # Discharge time update
                self.time_label.setText(f"Discharge Time: {time_str}")
            
                # Reset counter after update
                self.charge_counter = 0
        except:
            pass

# Run GUI application and create window
app = QtWidgets.QApplication(sys.argv)
window = BatteryMonitor()
window.show()

sys.exit(app.exec())

