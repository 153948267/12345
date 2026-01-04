#include "armor_detector.hpp"
#include <iostream>

int main() {
    Mat img, binary_img;
    LightParams myLightParams;
    ArmorParams myArmorParams;

    string resources_folder = "resources/rm_pic/";
    string pic_name = "002";
    string path = resources_folder + pic_name + ".jpg";
    
    cout << path << endl;

    int binary_thres = 30;
    int showResize = 100;

    // Callback function for binary_thres trackbar
    auto binary_thres_callback = [](int pos, void* userdata) {
        int* binary_thres = static_cast<int*>(userdata);
        *binary_thres = pos;
    };

    // Callback function for showResize trackbar
    auto showResize_callback = [](int pos, void* userdata) {
        int* showResize = static_cast<int*>(userdata);
        *showResize = pos;
    };

    namedWindow("Trackbars", WINDOW_NORMAL); // Create a resizable window
    resizeWindow("Trackbars", 640, 100); // Set the window size, adjust height as needed
    createTrackbar("binary_thres", "Trackbars", NULL, 255, binary_thres_callback, &binary_thres);
    createTrackbar("showResize", "Trackbars", NULL, 100, showResize_callback, &showResize);
    setTrackbarPos("binary_thres", "Trackbars", binary_thres);
    setTrackbarPos("showResize", "Trackbars", showResize);
    //imshow("Trackbars", Mat::zeros(1, 640, CV_8UC1)); // Display the "Trackbars" window. Not needed

    img = imread(path);

    VideoCapture cap("./v.mp4");

    while (1)
    {
        cap >> img;

        if (img.empty()) {
            std::cerr << "Error: Could not read frame from video file." << std::endl;
            break;
        }

        //binary_thres = getTrackbarPos("binary_thres", "Trackbars");
        //showResize = getTrackbarPos("showResize", "Trackbars");

        Detector myDetector(myLightParams, myArmorParams, binary_thres, EnemyColor::BLUE, true);

        myDetector.detect(img, pic_name);

        resize(myDetector.resultPic, myDetector.resultPic, Size(0, 0), (double)showResize / 100.0, (double)showResize / 100.0);

        imshow("result", myDetector.resultPic);
        
        if (waitKey(30) >= 0) break;
    }
    return 0;
}