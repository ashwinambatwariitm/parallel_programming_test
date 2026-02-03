/*
 * Road Anomaly Detection with pthread Pipeline
 * Thread 1: Capture
 * Thread 2: YOLOv8 ONNX Inference
 * Thread 3: Draw + Display
 *
 * MEMORY ALIGNMENT OPTIMIZATION:
 * - 64-byte alignment for ARM Cortex-A72 (Raspberry Pi 4) cache lines
 * - Reduces cache misses and improves memory bandwidth
 * - Prevents false sharing between pthread workers
 * - Enables better SIMD/NEON operations on aligned data
 *
 * Ubuntu 22.04 & Raspberry Pi 4 compatible
 */

#include <opencv2/opencv.hpp>
#include <onnxruntime_cxx_api.h>

#include <pthread.h>
#include <iostream>
#include <vector>
#include <string>
#include <deque>
#include <algorithm>
#include <numeric>
#include <chrono>
#include <cstring>

// ================= CONFIG =================

static const int   INPUT_SIZE     = 416;  // Match your model training size
static const float CONF_THRESHOLD = 0.35f; // Adjusted for better detection
static const float NMS_THRESHOLD  = 0.40f;

// Memory alignment for ARM/x86 cache lines (64 bytes)
static const size_t CACHE_LINE_SIZE = 64;

// ==========================================

const std::vector<std::string> CLASS_NAMES = {
    "longitudinal_crack",
    "transverse_crack",
    "alligator_crack",
    "other_corruption",
    "pothole"
};

const std::vector<cv::Scalar> CLASS_COLORS = {
    {255,255,0}, {255,0,255}, {255,165,0}, {0,0,255}, {255,0,0}
};

// ================= ALIGNED ALLOCATOR =================

template<typename T>
class AlignedAllocator {
public:
    using value_type = T;
    
    AlignedAllocator() = default;
    
    template<typename U>
    AlignedAllocator(const AlignedAllocator<U>&) {}
    
    T* allocate(size_t n) {
        size_t bytes = n * sizeof(T);
        void* ptr = nullptr;
        
        // Use posix_memalign for aligned allocation
        if (posix_memalign(&ptr, CACHE_LINE_SIZE, bytes) != 0) {
            throw std::bad_alloc();
        }
        
        return static_cast<T*>(ptr);
    }
    
    void deallocate(T* ptr, size_t) {
        free(ptr);
    }
    
    template<typename U>
    bool operator==(const AlignedAllocator<U>&) const { return true; }
    
    template<typename U>
    bool operator!=(const AlignedAllocator<U>&) const { return false; }
};

// Aligned vector type for better cache performance
template<typename T>
using AlignedVector = std::vector<T, AlignedAllocator<T>>;

// ================= DATA STRUCTURES =================

// Align FramePacket to cache line boundary to avoid false sharing between threads
struct alignas(CACHE_LINE_SIZE) FramePacket {
    int frameId;
    cv::Mat frame;
};

struct Detection {
    int classId;
    float conf;
    cv::Rect box;
};

struct DetectionResult {
    std::vector<Detection> detections;
};

// ================= THREAD SAFE QUEUE =================

class FrameQueue {
private:
    std::deque<FramePacket> q;
    pthread_mutex_t mutex;
    pthread_cond_t cond;
    bool stopped = false;

public:
    FrameQueue() {
        pthread_mutex_init(&mutex, nullptr);
        pthread_cond_init(&cond, nullptr);
    }

    ~FrameQueue() {
        pthread_mutex_destroy(&mutex);
        pthread_cond_destroy(&cond);
    }

    void push(FramePacket&& pkt) {
        pthread_mutex_lock(&mutex);
        q.push_back(std::move(pkt));
        pthread_cond_signal(&cond);
        pthread_mutex_unlock(&mutex);
    }

    bool pop(FramePacket& pkt) {
        pthread_mutex_lock(&mutex);
        while (q.empty() && !stopped)
            pthread_cond_wait(&cond, &mutex);

        if (stopped && q.empty()) {
            pthread_mutex_unlock(&mutex);
            return false;
        }

        pkt = std::move(q.front());
        q.pop_front();
        pthread_mutex_unlock(&mutex);
        return true;
    }

    void stop() {
        pthread_mutex_lock(&mutex);
        stopped = true;
        pthread_cond_broadcast(&cond);
        pthread_mutex_unlock(&mutex);
    }
};

// ================= PREPROCESS =================

AlignedVector<float> matToTensor(const cv::Mat& frame) {
    cv::Mat resized, rgb, fimg;
    cv::resize(frame, resized, {INPUT_SIZE, INPUT_SIZE});
    cv::cvtColor(resized, rgb, cv::COLOR_BGR2RGB);
    rgb.convertTo(fimg, CV_32F, 1.0 / 255.0);

    // Use aligned vector for better cache performance
    AlignedVector<float> tensor(INPUT_SIZE * INPUT_SIZE * 3);
    std::vector<cv::Mat> ch(3);
    cv::split(fimg, ch);

    int sz = INPUT_SIZE * INPUT_SIZE;
    // Aligned memory allows better SIMD/cache line utilization
    for (int i = 0; i < 3; ++i)
        std::memcpy(tensor.data() + i * sz,
                    ch[i].data,
                    sz * sizeof(float));

    return tensor;
}

// ================= NMS =================

std::vector<int> nms(const std::vector<cv::Rect>& boxes,
                     const std::vector<float>& scores) {
    std::vector<int> order(scores.size());
    std::iota(order.begin(), order.end(), 0);

    std::sort(order.begin(), order.end(),
              [&](int a, int b) { return scores[a] > scores[b]; });

    std::vector<bool> sup(scores.size(), false);
    std::vector<int> keep;

    for (size_t i = 0; i < order.size(); ++i) {
        int idx = order[i];
        if (sup[idx]) continue;

        keep.push_back(idx);
        for (size_t j = i + 1; j < order.size(); ++j) {
            int next = order[j];
            if (sup[next]) continue;

            float inter = (boxes[idx] & boxes[next]).area();
            float uni = boxes[idx].area() + boxes[next].area() - inter;
            if (inter / uni > NMS_THRESHOLD)
                sup[next] = true;
        }
    }
    return keep;
}

// ================= POSTPROCESS =================

DetectionResult postprocess(const float* out, const cv::Mat& frame) {
    DetectionResult r;

    const int numClasses = CLASS_NAMES.size();
    const int numDet = 3549; // For INPUT_SIZE=416 use 3549, for 320 use ~2100
    const int stride = numDet;

    float sx = (float)frame.cols / INPUT_SIZE;
    float sy = (float)frame.rows / INPUT_SIZE;

    std::vector<cv::Rect> boxes;
    std::vector<float> scores;
    std::vector<int> classIds;

    for (int i = 0; i < numDet; ++i) {
        float cx = out[i];
        float cy = out[stride + i];
        float w  = out[2 * stride + i];
        float h  = out[3 * stride + i];

        float best = 0.f;
        int cid = 0;
        for (int c = 0; c < numClasses; ++c) {
            float s = out[(4 + c) * stride + i];
            if (s > best) {
                best = s;
                cid = c;
            }
        }

        if (best < CONF_THRESHOLD) continue;

        int x1 = std::max(0, std::min(int((cx - w/2) * sx), frame.cols - 1));
        int y1 = std::max(0, std::min(int((cy - h/2) * sy), frame.rows - 1));
        int x2 = std::max(0, std::min(int((cx + w/2) * sx), frame.cols - 1));
        int y2 = std::max(0, std::min(int((cy + h/2) * sy), frame.rows - 1));

        if (x2 <= x1 || y2 <= y1) continue;

        boxes.emplace_back(x1, y1, x2 - x1, y2 - y1);
        scores.push_back(best);
        classIds.push_back(cid);
    }

    auto keep = nms(boxes, scores);
    for (int k : keep)
        r.detections.push_back({classIds[k], scores[k], boxes[k]});

    return r;
}

// ================= DRAW =================

void drawDetections(cv::Mat& frame, const DetectionResult& r) {
    for (const auto& d : r.detections) {
        cv::rectangle(frame, d.box, CLASS_COLORS[d.classId], 2);
        std::string lbl =
            CLASS_NAMES[d.classId] + " " + cv::format("%.2f", d.conf);
        cv::putText(frame, lbl,
                    {d.box.x, std::max(20, d.box.y - 5)},
                    cv::FONT_HERSHEY_SIMPLEX, 0.5,
                    CLASS_COLORS[d.classId], 1);
    }
}

// ================= THREAD ARGS =================

struct CaptureArgs {
    FrameQueue* out;
    std::string videoPath;
};

struct InferArgs {
    FrameQueue* in;
    FrameQueue* out;
    Ort::Session* session;
    const char** inputNames;
    const char** outputNames;
};

struct DisplayArgs {
    FrameQueue* in;
#ifdef SAVEOUTPUT
    std::string outputPath;
    int frameWidth;
    int frameHeight;
    double fps;
#endif
};

// ================= THREAD FUNCTIONS =================

void* captureThread(void* arg) {
    auto* a = static_cast<CaptureArgs*>(arg);
    cv::VideoCapture cap(a->videoPath);

    if (!cap.isOpened()) {
        std::cerr << "❌ Capture failed\n";
        a->out->stop();
        return nullptr;
    }

    std::cout << "✓ Capture thread started" << std::endl;
    int id = 0;
    cv::Mat frame;
    while (cap.read(frame)) {
        a->out->push({id++, frame.clone()});
        if (id % 100 == 0) {
            std::cout << "Captured " << id << " frames" << std::endl;
        }
    }
    std::cout << "✓ Capture complete: " << id << " frames" << std::endl;
    a->out->stop();
    return nullptr;
}

void* inferenceThread(void* arg) {
    auto* a = static_cast<InferArgs*>(arg);
    FramePacket pkt;

    while (a->in->pop(pkt)) {
        auto tensor = matToTensor(pkt.frame);

        std::vector<int64_t> shape = {1,3,INPUT_SIZE,INPUT_SIZE};
        Ort::Value input = Ort::Value::CreateTensor<float>(
            Ort::MemoryInfo::CreateCpu(
                OrtArenaAllocator, OrtMemTypeDefault),
            tensor.data(), tensor.size(),
            shape.data(), shape.size());

        auto outputs = a->session->Run(
            Ort::RunOptions{nullptr},
            a->inputNames, &input, 1,
            a->outputNames, 1);

        auto* out = outputs[0].GetTensorMutableData<float>();
        auto result = postprocess(out, pkt.frame);

        drawDetections(pkt.frame, result);
        a->out->push(std::move(pkt));
    }
    a->out->stop();
    return nullptr;
}

void* displayThread(void* arg) {
    auto* a = static_cast<DisplayArgs*>(arg);
    FramePacket pkt;

#ifdef SAVEOUTPUT
    // Initialize VideoWriter for saving output
    cv::VideoWriter writer;
    int fourcc = cv::VideoWriter::fourcc('m', 'p', '4', 'v');
    writer.open(a->outputPath, fourcc, a->fps, 
               cv::Size(a->frameWidth, a->frameHeight));
    if (writer.isOpened()) {
        std::cout << "✓ Saving output to: " << a->outputPath << std::endl;
    } else {
        std::cerr << "❌ Failed to create output video file" << std::endl;
    }
#endif

    auto startTime = std::chrono::steady_clock::now();
    int frameCount = 0;

    while (a->in->pop(pkt)) {
        frameCount++;
        
        // Calculate and display FPS
        auto currentTime = std::chrono::steady_clock::now();
        double elapsed = std::chrono::duration<double>(currentTime - startTime).count();
        if (elapsed > 0) {
            double fps = frameCount / elapsed;
            std::string fpsText = cv::format("FPS: %.1f", fps);
            cv::putText(pkt.frame, fpsText, {10, 30},
                       cv::FONT_HERSHEY_SIMPLEX, 0.7, {0, 255, 0}, 2);
        }
        
#ifdef SAVEOUTPUT
        // Write frame to output video
        if (writer.isOpened()) {
            writer.write(pkt.frame);
        }
#endif
        
        cv::imshow("Road Anomaly Detection", pkt.frame);
        if (cv::waitKey(1) == 27) break;
    }
    
#ifdef SAVEOUTPUT
    // Release VideoWriter
    if (writer.isOpened()) {
        writer.release();
        std::cout << "✓ Output video saved: " << a->outputPath << std::endl;
    }
#endif
    
    auto endTime = std::chrono::steady_clock::now();
    double totalTime = std::chrono::duration<double>(endTime - startTime).count();
    std::cout << "✓ Display complete: " << frameCount << " frames" << std::endl;
    std::cout << "  Average FPS: " << (frameCount / totalTime) << std::endl;
    
    return nullptr;
}

// ================= MAIN =================

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "Usage: " << argv[0]
                  << " model.onnx video.mp4\n";
        return -1;
    }

    std::string modelPath = argv[1];
    std::string videoPath = argv[2];

    std::cout << "Loading model: " << modelPath << std::endl;
    std::cout << "Loading video: " << videoPath << std::endl;

#ifdef SAVEOUTPUT
    // Get video properties for output writer
    std::string outputPath = "output_detections.mp4";
    cv::VideoCapture tempCap(videoPath);
    if (!tempCap.isOpened()) {
        std::cerr << "❌ Cannot open video file" << std::endl;
        return -1;
    }
    int frameWidth = static_cast<int>(tempCap.get(cv::CAP_PROP_FRAME_WIDTH));
    int frameHeight = static_cast<int>(tempCap.get(cv::CAP_PROP_FRAME_HEIGHT));
    double fps = tempCap.get(cv::CAP_PROP_FPS);
    tempCap.release();
    std::cout << "Video: " << frameWidth << "x" << frameHeight << " @ " << fps << " FPS" << std::endl;
    std::cout << "Output: " << outputPath << std::endl;
#endif

    Ort::Env env(ORT_LOGGING_LEVEL_WARNING, "YOLOv8");
    Ort::SessionOptions opt;
    opt.SetIntraOpNumThreads(2);
    opt.SetInterOpNumThreads(1);
    opt.SetGraphOptimizationLevel(
        GraphOptimizationLevel::ORT_ENABLE_ALL);

    Ort::Session session(env, modelPath.c_str(), opt);
    std::cout << "Model loaded successfully!" << std::endl;
    Ort::AllocatorWithDefaultOptions alloc;

    auto inNameAlloc = session.GetInputNameAllocated(0, alloc);
    auto outNameAlloc = session.GetOutputNameAllocated(0, alloc);
    
    const char* inputNames[]  = { inNameAlloc.get() };
    const char* outputNames[] = { outNameAlloc.get() };

    FrameQueue q1, q2;

    CaptureArgs capA { &q1, videoPath };
    InferArgs   infA { &q1, &q2, &session, inputNames, outputNames };
#ifdef SAVEOUTPUT
    DisplayArgs dspA { &q2, outputPath, frameWidth, frameHeight, fps };
#else
    DisplayArgs dspA { &q2 };
#endif

    std::cout << "Starting 3-thread pipeline..." << std::endl;
    std::cout << "  Thread 1: Video capture" << std::endl;
    std::cout << "  Thread 2: ONNX inference" << std::endl;
    std::cout << "  Thread 3: Display output" << std::endl;
    std::cout << "Press ESC in video window to quit" << std::endl;

    pthread_t tCap, tInf, tDisp;
    pthread_create(&tCap, nullptr, captureThread, &capA);
    pthread_create(&tInf, nullptr, inferenceThread, &infA);
    pthread_create(&tDisp, nullptr, displayThread, &dspA);

    pthread_join(tCap, nullptr);
    pthread_join(tInf, nullptr);
    pthread_join(tDisp, nullptr);

    std::cout << "Pipeline completed." << std::endl;
    return 0;
}
