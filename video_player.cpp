#include <opencv2/opencv.hpp>
#include <iostream>
#include <chrono>
#include <vector>
#include <numeric>
#include <queue>
#include <pthread.h>
#include <unistd.h>

// Thread-safe Queue
class FrameQueue {
private:
    std::queue<cv::Mat> queue;
    pthread_mutex_t mutex;
    pthread_cond_t cond;
    bool finished;

public:
    FrameQueue() {
        pthread_mutex_init(&mutex, NULL);
        pthread_cond_init(&cond, NULL);
        finished = false;
    }

    ~FrameQueue() {
        pthread_mutex_destroy(&mutex);
        pthread_cond_destroy(&cond);
    }

    void push(const cv::Mat& frame) {
        pthread_mutex_lock(&mutex);
        // Optional: limit queue size to prevent memory issues
        while (queue.size() >= 10 && !finished) {
            pthread_mutex_unlock(&mutex);
            usleep(1000); // Wait 1ms
            pthread_mutex_lock(&mutex);
        }
        queue.push(frame);
        pthread_cond_signal(&cond); // Signal consumer
        pthread_mutex_unlock(&mutex);
    }

    bool pop(cv::Mat& frame) {
        pthread_mutex_lock(&mutex);
        while (queue.empty() && !finished) {
            pthread_cond_wait(&cond, &mutex);
        }
        
        if (queue.empty() && finished) {
            pthread_mutex_unlock(&mutex);
            return false;
        }

        frame = queue.front();
        queue.pop();
        pthread_mutex_unlock(&mutex);
        return true;
    }

    void setFinished() {
        pthread_mutex_lock(&mutex);
        finished = true;
        pthread_cond_broadcast(&cond); // Wake up all waiting threads
        pthread_mutex_unlock(&mutex);
    }

    // Add function to check size (useful for debugging/limiting)
    size_t size() {
        pthread_mutex_lock(&mutex);
        size_t s = queue.size();
        pthread_mutex_unlock(&mutex);
        return s;
    }
};

// Global queues for pipeline
FrameQueue q_capture_to_preprocess;
FrameQueue q_preprocess_to_process;
FrameQueue q_process_to_display;
FrameQueue q_buffer_pool; // New: Pool of reusable empty frames

// Global video source
cv::VideoCapture cap;
int frameCount = 0;
bool quit_requested = false;
int POOL_SIZE = 10; // Number of buffers in the pool

// Profiling variables (now protected by mutex)
pthread_mutex_t profiling_mutex = PTHREAD_MUTEX_INITIALIZER;
double totalCaptureTime = 0;
double totalPreprocessTime = 0;
double totalProcessTime = 0;
double totalDrawTime = 0;
double totalDisplayTime = 0;

// Preprocessing function to resize frame
void preprocess(const cv::Mat& input, cv::Mat& output) {
    cv::resize(input, output, cv::Size(320, 320));
}

// Processing function to blur frame
void process(const cv::Mat& input, cv::Mat& output) {
    cv::GaussianBlur(input, output, cv::Size(5, 5), 0);
}

// Function to draw random bounding boxes
void drawboundingbox(cv::Mat& image) {
    int rows = image.rows;
    int cols = image.cols;
    
    // Draw 3 random bounding boxes
    for (int i = 0; i < 3; i++) {
        // Random block size (between 20 and 80)
        int w = rand() % 60 + 20;
        int h = rand() % 60 + 20;
        
        // Random position
        int x = rand() % (cols - w);
        int y = rand() % (rows - h);
        
        // Draw rectangle
        cv::rectangle(image, cv::Rect(x, y, w, h), cv::Scalar(0, 0, 255), 2);
    }
}

// Thread 1: Read frames from camera
void* capture_thread(void* arg) {
    std::cout << "Capture thread started." << std::endl;
    cv::Mat frame;
    cv::Mat buffer;
    
    while (!quit_requested) {
        // 1. Get a buffer from the pool (wait if empty)
        // Note: For simplicity, we loop until we get one. In prod, use condition variable.
        // We use the existing pop logic which waits if empty unless finished.
        // But since pool isn't 'finished', we might need to handle empty case if pool isn't initialized??
        // Actually, we initialized pool in main, so it should be fine.
        
        if (!q_buffer_pool.pop(buffer)) {
             // Should not happen unless setFinished is called on pool, 
             // but if we are faster than display returning frames, we might wait here.
             // This acts as flow control!
             if(quit_requested) break;
             continue;
        }

        auto start = std::chrono::high_resolution_clock::now();
        // 2. Read directly into this buffer
        cap >> buffer; 
        auto end = std::chrono::high_resolution_clock::now();
        
        if (buffer.empty()) {
            std::cout << "Capture thread: End of video" << std::endl;
            // Return empty buffer or just quit? Let's just break.
            break;
        }
        pthread_mutex_lock(&profiling_mutex);
        totalCaptureTime += std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        pthread_mutex_unlock(&profiling_mutex);
        
        // 3. Push the filled buffer to next stage
        q_capture_to_preprocess.push(buffer); 
    }
    q_capture_to_preprocess.setFinished();
    return NULL;
}

// Thread 2: Run preprocess
void* preprocess_thread(void* arg) {
    std::cout << "Preprocess thread started." << std::endl;
    cv::Mat frame;
    while (q_capture_to_preprocess.pop(frame)) {
        if (quit_requested) break;
        
        cv::Mat output;
        auto start = std::chrono::high_resolution_clock::now();
        preprocess(frame, output);
        auto end = std::chrono::high_resolution_clock::now();
        
        pthread_mutex_lock(&profiling_mutex);
        totalPreprocessTime += std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        pthread_mutex_unlock(&profiling_mutex);
        q_preprocess_to_process.push(output);
        
        // IMPORTANT: Because preprocess resizes (creates NEW image matrix 'output'),
        // the original 'frame' buffer is no longer needed. We must return it to pool.
        q_buffer_pool.push(frame);
    }
    q_preprocess_to_process.setFinished();
    return NULL;
}

// Thread 3: Run process (and draw bounding box)
void* process_thread(void* arg) {
    std::cout << "Process thread started." << std::endl;
    cv::Mat frame;
    while (q_preprocess_to_process.pop(frame)) {
        if (quit_requested) break;
        
        cv::Mat output;
        auto startProcess = std::chrono::high_resolution_clock::now();
        process(frame, output);
        auto endProcess = std::chrono::high_resolution_clock::now();
        
        auto startDraw = std::chrono::high_resolution_clock::now();
        drawboundingbox(output);
        auto endDraw = std::chrono::high_resolution_clock::now();
        
        pthread_mutex_lock(&profiling_mutex);
        totalProcessTime += std::chrono::duration_cast<std::chrono::microseconds>(endProcess - startProcess).count();
        totalDrawTime += std::chrono::duration_cast<std::chrono::microseconds>(endDraw - startDraw).count();
        pthread_mutex_unlock(&profiling_mutex);
        
        q_process_to_display.push(output);
        // Note: 'frame' here came from preprocess (the resized one). 
        // Since 'process' creates new 'output', 'frame' is done. 
        // We can just let it go out of scope, OR if we had a pool for small images too, we'd return it.
        // For now, only the LARGE (capture) frames are pooled.
    }
    q_process_to_display.setFinished();
    return NULL;
}

// Thread 4: Run display
void* display_thread(void* arg) {
    std::cout << "Display thread started." << std::endl;
    cv::Mat frame;
    
    // Create window in display thread (HighGUI often requires this or main thread)
    // Note: On some systems, creating window in main thread is safer.
    // We'll try creating it here since this is the "Display" thread.
    cv::namedWindow("Video Player", cv::WINDOW_AUTOSIZE);

    while (q_process_to_display.pop(frame)) {
        frameCount++;
        
        std::string frameText = "Frame: " + std::to_string(frameCount);
        cv::putText(frame, frameText, cv::Point(10, 30), 
                    cv::FONT_HERSHEY_SIMPLEX, 1, cv::Scalar(0, 255, 0), 2);
        
        auto start = std::chrono::high_resolution_clock::now();
        cv::imshow("Video Player", frame);
        auto end = std::chrono::high_resolution_clock::now();
        pthread_mutex_lock(&profiling_mutex);
        totalDisplayTime += std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        pthread_mutex_unlock(&profiling_mutex);
        
        char key = (char)cv::waitKey(1); // 1ms delay for responsiveness
        if (key == 'q' || key == 27) {
            quit_requested = true;
            // Wake up other threads so they can exit 
            // (Note: queues handle finished flag, but we also set global quit)
             break;
        }
    }
    return NULL;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cout << "Usage: " << argv[0] << " <video_path>" << std::endl;
        return -1;
    }

    std::string videoPath = argv[1];
    
    // Open the video file
    cap.open(videoPath);
    
    // Check if video opened successfully
    if (!cap.isOpened()) {
        std::cout << "ERROR: Cannot open video file: " << videoPath << std::endl;
        return -1;
    }
    
    pthread_t t1, t2, t3, t4;

    // Initialize Buffer Pool BEFORE creating threads
    // Allocate POOL_SIZE empty frames. 
    // They will be sized/allocated upon first use by cap >> frame, 
    // and then reused forever.
    for (int i = 0; i < POOL_SIZE; i++) {
        q_buffer_pool.push(cv::Mat()); 
    }

    // Create threads AFTER initializing buffer pool
    pthread_create(&t1, NULL, capture_thread, NULL);
    pthread_create(&t2, NULL, preprocess_thread, NULL);
    pthread_create(&t3, NULL, process_thread, NULL);
    pthread_create(&t4, NULL, display_thread, NULL);

    // Wait for threads to finish
    pthread_join(t1, NULL);
    pthread_join(t2, NULL);
    pthread_join(t3, NULL);
    pthread_join(t4, NULL);
    
    cap.release();
    std::cout << "\nTotal frames processed: " << frameCount << std::endl;

    if (frameCount > 0) {
        std::cout << "\n--- Profiling Results (Average time per frame) ---" << std::endl;
        std::cout << "Capture Time: " << (totalCaptureTime / frameCount) / 1000.0 << " ms" << std::endl;
        std::cout << "Preprocess (Resize) Time: " << (totalPreprocessTime / frameCount) / 1000.0 << " ms" << std::endl;
        std::cout << "Process (Blur) Time: " << (totalProcessTime / frameCount) / 1000.0 << " ms" << std::endl;
        std::cout << "Draw Bounding Box Time: " << (totalDrawTime / frameCount) / 1000.0 << " ms" << std::endl;
        std::cout << "Display Time: " << (totalDisplayTime / frameCount) / 1000.0 << " ms" << std::endl;
        
        double totalTime = totalCaptureTime + totalPreprocessTime + totalProcessTime + totalDrawTime + totalDisplayTime;
        std::cout << "Total Pipeline Latency: " << (totalTime / frameCount) / 1000.0 << " ms" << std::endl;
    }

    return 0;
}
