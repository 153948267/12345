#include "armor_detector.hpp"

#include <iostream>


int main() {
	Mat img,binary_img;
    LightParams myLightParams;
    ArmorParams myArmorParams;

	string resources_folder = "resources/rm_pic/";

	string pic_name = "002";

	string path = resources_folder + pic_name + ".jpg";
	
	cout<<path<<endl;

	int binary_thres = 75;
	int showResize = 100;
	namedWindow("Trackbars", (640, 200));
	createTrackbar("binary_thres", "Trackbars", &binary_thres, 255);
	createTrackbar("showResize", "Trackbars", &showResize, 100);



	img = imread(path);

	VideoCapture cap("../v.mp4");

	while (1)
	{
		cap>>img;

		// resize(img,img,Size(640,480));

		Deterctor myDeterctor(myLightParams,myArmorParams,binary_thres,EnemyColor::BLUE,true);

		myDeterctor.deterct(img,pic_name);

		resize(myDeterctor.resultPic,myDeterctor.resultPic,Size(0,0),(double)showResize/100.0,(double)showResize/100.0);

		imshow("result",myDeterctor.resultPic);
		
		waitKey(5);

	}
	


	return 0;
}