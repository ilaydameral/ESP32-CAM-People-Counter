import socket
import threading
import cv2
import time
import queue
import urllib.request
import numpy as np
from ultralytics import YOLO

# ================= CONFIGURATION =================
HOST = "0.0.0.0"
PORT = 6000
ESP32_URL = "http://YOUR_ESP32_IP/capture"

# ================= MODEL INITIALIZATION =================
print("[INFO] Loading YOLO model...")
model = YOLO("yolov8n.pt") 
print("[INFO] Model loaded successfully.")

# Global Variables
camera_active = False
count = 0
last_human_seen_time = 0 

def automatic_brightness_and_contrast(image, clip_hist_percent=1):
    """ Automatic brightness and contrast adjustment."""
    try:
        gray = cv2.cvtColor(image, cv2.COLOR_BGR2GRAY)
        hist = cv2.calcHist([gray],[0],None,[256],[0,256])
        hist_size = len(hist)
        accumulator = []
        accumulator.append(float(hist[0]))
        for index in range(1, hist_size):
            accumulator.append(accumulator[index -1] + float(hist[index]))
        maximum = accumulator[-1]
        clip_hist_percent *= (maximum/100.0)
        minimum_gray = 0
        while accumulator[minimum_gray] < clip_hist_percent:
            minimum_gray += 1
        maximum_gray = hist_size -1
        while accumulator[maximum_gray] >= (maximum - clip_hist_percent):
            maximum_gray -= 1
        alpha = 255 / (maximum_gray - minimum_gray)
        beta = -minimum_gray * alpha
        return cv2.convertScaleAbs(image, alpha=alpha, beta=beta)
    except:
        return image

def connection_listener():
    """Handles TCP connections and Sensor Data."""
    global count, camera_active, last_human_seen_time
    
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.bind((HOST, PORT))
    s.listen(1)
    print(f"[TCP] Server listening on port: {PORT}")

    while True:
        try:
            conn, addr = s.accept()
            print(f"[CONN] ESP32 Connected: {addr}")
            
            while True:
                data = conn.recv(1024)
                if not data: break
                msg = data.decode('utf-8').strip()
                
                # Command Processing
                if "START" in msg:
                    print("[PIR] Motion Detected -> CAMERA ACTIVE")
                    camera_active = True
                
                elif "STOP" in msg:
                    print("[PIR] Motion Stopped -> CAMERA STANDBY")
                    camera_active = False 

                elif "DIR:IN" in msg:
                    print("[SENSOR] Entry attempt detected...")
                    
                    # Memory Logic (5 Seconds)
                    time_diff = time.time() - last_human_seen_time
                    
                    if time_diff < 5.0:  
                        count += 1
                        print(f"[SUCCESS] Entry Confirmed. Current Count: {count}")
                    else:
                        print(f"[REJECT] Entry Denied. No human detected in last {time_diff:.1f}s.")
                
                elif "DIR:OUT" in msg:
                    print("[SENSOR] Exit detected.")
                    if count > 0: count -= 1
                    print(f"[INFO] Count Updated: {count}")

        except Exception as e:
            print(f"[ERROR] Connection error: {e}")
        finally:
            conn.close()

def video_processing_thread():
    """Fetches images, runs YOLO, and updates the UI."""
    global last_human_seen_time, camera_active
    
    while True:
        if camera_active:
            try:
                # Fetch image from ESP32
                img_resp = urllib.request.urlopen(ESP32_URL, timeout=2)
                imgnp = np.array(bytearray(img_resp.read()), dtype=np.uint8)
                frame = cv2.imdecode(imgnp, -1)
                
                if frame is not None:
                    # Apply image correction
                    try: frame = automatic_brightness_and_contrast(frame)
                    except: pass

                    # Run YOLO Inference
                    results = model(frame, verbose=False)
                    
                    for r in results:
                        boxes = r.boxes
                        for box in boxes:
                            cls_id = int(box.cls[0])
                            conf = float(box.conf[0])
                            x1, y1, x2, y2 = map(int, box.xyxy[0])
                            
                            # Detection Threshold (35%)
                            if cls_id == 0 and conf > 0.35: 
                                last_human_seen_time = time.time() 
                                label = f"HUMAN {conf:.2f}"
                                color = (0, 255, 0) # Green
                            else:
                                label = f"OBJ {cls_id}"
                                color = (0, 0, 255) # Red

                            # Draw Box
                            cv2.rectangle(frame, (x1, y1), (x2, y2), color, 1)
                            # Smaller Label Font
                            cv2.putText(frame, label, (x1, y1 - 5), cv2.FONT_HERSHEY_SIMPLEX, 0.4, color, 1)

                    # --- UI OVERLAY  ---
                    
                    # COUNT: Top Left
                    cv2.putText(frame, f"COUNT: {count}", (5, 20), cv2.FONT_HERSHEY_SIMPLEX, 0.6, (255, 0, 0), 2)
                    
                    time_diff = time.time() - last_human_seen_time
                    if time_diff < 5.0:
                        status_msg = "STATUS: PASS"
                        status_color = (0, 255, 0)
                    else:
                        status_msg = "STATUS: WAIT"
                        status_color = (0, 0, 255)
                        
                    # STATUS: Bottom Left
                    cv2.putText(frame, status_msg, (5, 110), cv2.FONT_HERSHEY_SIMPLEX, 0.4, status_color, 1)
                    
                    # --- RESIZE FOR DISPLAY ONLY ---
                    display_frame = cv2.resize(frame, (480, 360), interpolation=cv2.INTER_NEAREST)
                    
                    cv2.imshow("SMART SECURITY SYSTEM", display_frame)
                    
                    if cv2.waitKey(1) & 0xFF == ord('q'):
                        break
                    
                    # Short delay for network stability
                    time.sleep(0.05) 
                    
                else:
                    time.sleep(0.1)
            except Exception as e:
                # Print error if stream fails
                # print(f"[VIDEO ERROR] {e}") 
                time.sleep(0.1)
        else:
            time.sleep(0.1)
    
    cv2.destroyAllWindows()

if __name__ == "__main__":
    t_server = threading.Thread(target=connection_listener, daemon=True)
    t_server.start()
    video_processing_thread()
