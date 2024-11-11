#include "armor_detector.hpp"

void Deterctor::deterct(const Mat &input,string picName){
  if (is_drawArmor)
    resultPic = input.clone();

  Mat binary_img;
  binary_img = preprocessImage(input);

  auto lights_ = findLights(input, binary_img);

  auto armors_ = matchLights(lights_,input);

  // if (!armors_.empty()) {
  //   // Parallel processing
  //   for_each(
  //     std::execution::par, armors_.begin(), armors_.end(), [this, &input](Armor &armor) {
  //       // 4. Extract the number image
  //       armor.number_img = extractNumber(input, armor);
  //     });
  // }
  for (long unsigned int i = 0;i < armors_.size();i++){
    armors_[i].number_img = extractNumber(input, armors_[i]);
  }

  // draw and save resultPic
  if (is_drawArmor){
    // resultPic = input.clone();
    for (long unsigned int i = 0;i < armors_.size();i++){
      armors_[i].drawArmor(resultPic);
      imwrite("./result/num_"+picName+"_"+to_string(i)+".jpg",armors_[i].number_img);
      imwrite("./result/num_"+picName+"_"+to_string(i)+".jpg",armors_[i].number_img);
    }
    imwrite("./result/result_"+picName+"_"+to_string(binary_thres)+".jpg",resultPic);
  }
}

Mat Deterctor::preprocessImage(const Mat &rgb_img) {
  Mat img;
  cvtColor(rgb_img, img, COLOR_RGB2GRAY);

  Mat binary_img;

  threshold(img, binary_img, binary_thres, 255, THRESH_BINARY);

  return binary_img;
}

bool Deterctor::isLight(const Light &light) {
  // The ratio of light (short side / long side)
  float ratio = light.width / light.length;
  bool ratio_ok = light_params.min_ratio < ratio && ratio < light_params.max_ratio;

  bool angle_ok = (light.tilt_angle < (light_params.max_angle + 90.0))
  					&& (light.tilt_angle > (90.0-light_params.max_angle));


  bool is_light = ratio_ok && angle_ok;

  return is_light;
}

vector<Light> Deterctor::findLights(const Mat &rgb_img,const Mat &binary_img){

  vector<vector<cv::Point>> contours;
  vector<cv::Vec4i> hierarchy;
  findContours(binary_img, contours, hierarchy, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_NONE);
  
  vector<Light> lights;

  for (const auto &contour : contours) {
    if (contour.size() < 6) continue;

    auto light = Light(contour);

    if (isLight(light)) {
        // 004 (在确定是灯条时只需要判断是否是灯条的属性(形状)，确认是灯条后再获得颜色等属性)
        int sum_r = 0, sum_b = 0;
        for (const auto &point : contour) {
          sum_r += rgb_img.at<cv::Vec3b>(point.y, point.x)[0];
          sum_b += rgb_img.at<cv::Vec3b>(point.y, point.x)[2];
        }
      if (std::abs(sum_r - sum_b) / static_cast<int>(contour.size()) >
          light_params.color_diff_thresh) {
          light.color = sum_r > sum_b ? EnemyColor::RED : EnemyColor::BLUE;
      }
      if (light.color == ourColor){
        lights.emplace_back(light);
        light.drawLight(resultPic);
      }
    }
  }
  std::sort(lights.begin(), lights.end(), [](const Light &l1, const Light &l2) {
    return l1.center.x < l2.center.x;
  }); // 101
  return lights;
}

bool Deterctor::containLight(const int i, const int j, const vector<Light> &lights){
  const Light &light_1 = lights.at(i), light_2 = lights.at(j);
  auto points = std::vector<cv::Point2f>{light_1.top, light_1.bottom, light_2.top, light_2.bottom};
  auto bounding_rect = cv::boundingRect(points);
  double avg_length = (light_1.length + light_2.length) / 2.0;
  double avg_width = (light_1.width + light_2.width) / 2.0;
  // Only check lights in between
  for (int k = i + 1; k < j; k++) {
    const Light &test_light = lights.at(k);

    // 防止数字干扰
    if (test_light.width > 2 * avg_width) {
      continue;
    }
    // 防止红点准星或弹丸干扰
    if (test_light.length < 0.5 * avg_length) {
      continue;
    }

    if (bounding_rect.contains(test_light.top) || bounding_rect.contains(test_light.bottom) ||
        bounding_rect.contains(test_light.center)) {
      return true;
    }
  }
  return false;
}

ArmorType Deterctor::isArmor(const Light &light_1, const Light &light_2){
  // Ratio of the length of 2 lights (short side / long side)
  float light_length_ratio = light_1.length < light_2.length ? light_1.length / light_2.length
                                                             : light_2.length / light_1.length;
  bool light_ratio_ok = light_length_ratio > armor_params.min_light_ratio;

  // Distance between the center of 2 lights (unit : light length)
  float avg_light_length = (light_1.length + light_2.length) / 2;
  float center_distance = cv::norm(light_1.center - light_2.center) / avg_light_length;
  bool center_distance_ok = (armor_params.min_small_center_distance <= center_distance &&
                             center_distance < armor_params.max_small_center_distance) ||
                            (armor_params.min_large_center_distance <= center_distance &&
                             center_distance < armor_params.max_large_center_distance);

  // Angle of light center connection
  cv::Point2f diff = light_1.center - light_2.center;
  float angle = std::abs(std::atan(diff.y / diff.x)) / CV_PI * 180;
  float angle_difference = std::abs(light_1.tilt_angle - light_2.tilt_angle);
  bool angle_ok = angle < armor_params.max_angle && angle_difference < armor_params.max_angle_difference;

  bool is_armor = light_ratio_ok && center_distance_ok && angle_ok;

  // Judge armor type
  ArmorType type;
  if (is_armor) {
    type = center_distance > armor_params.min_large_center_distance ? ArmorType::LARGE
                                                                    : ArmorType::SMALL;
  } else {
    type = ArmorType::INVALID;
  }

  return type;
}

std::vector<Armor> Deterctor::matchLights(const std::vector<Light> &lights,const Mat &img){
  
  std::vector<Armor> armors;
  // Loop all the pairing of lights
  for (auto light_1 = lights.begin(); light_1 != lights.end(); light_1++) {
    // if (light_1->color != detect_color) continue;
    double max_iter_width = light_1->length * armor_params.max_large_center_distance;
    double min_iter_width = light_1 -> width;

    for (auto light_2 = light_1 + 1; light_2 != lights.end(); light_2++) {

      //change
      double distance_1_2 = light_2->center.x - light_1->center.x;
      if (distance_1_2 < min_iter_width) continue;
      if (distance_1_2 > max_iter_width) break;

      // if (light_2->color != detect_color) continue;
      if (containLight(light_1 - lights.begin(), light_2 - lights.begin(), lights)) {
        continue;
      }  
      
      //if (light_2->center.x - light_1->center.x > max_iter_width) break;

      auto type = isArmor(*light_1, *light_2);
      if (type != ArmorType::INVALID) {
        auto armor = Armor(*light_1, *light_2);
        armor.type = type;
        armors.emplace_back(armor);
      }
    }
  }

  return armors;
}

Mat Deterctor::extractNumber(const Mat &src, Armor &armor){
  // Light length in image
  static const int light_length = 12;
  // Image size after warp
  static const int warp_height = 28;
  static const int small_armor_width = 32;
  static const int large_armor_width = 54;
  // Number ROI size
  static const Size roi_size(20, 28);
  static const Size input_size(28*10, 28*10);

  // Warp perspective transform
  // Point2f lights_vertices_p[4] = {
  //   armor.left_light.bottom, armor.left_light.top, armor.right_light.top, armor.right_light.bottom};

  armor.lights_vertices[0] = armor.left_light.bottom;
  armor.lights_vertices[1] = armor.left_light.top;
  armor.lights_vertices[2] = armor.right_light.top;
  armor.lights_vertices[3] = armor.right_light.bottom;


  const int top_light_y = (warp_height - light_length) / 2 - 1;
  const int bottom_light_y = top_light_y + light_length;
  const int warp_width = armor.type == ArmorType::SMALL ? small_armor_width : large_armor_width;
  Point2f target_vertices[4] = {
    Point(0, bottom_light_y),
    Point(0, top_light_y),
    Point(warp_width - 1, top_light_y),
    Point(warp_width - 1, bottom_light_y),
  };
  Mat number_image;
  auto rotation_matrix = getPerspectiveTransform(armor.lights_vertices, target_vertices);
  warpPerspective(src, number_image, rotation_matrix, Size(warp_width, warp_height));

  // Get ROI
  number_image = number_image(Rect(Point((warp_width - roi_size.width) / 2, 0), roi_size));

  // Binarize
  cvtColor(number_image, number_image, COLOR_RGB2GRAY);
  threshold(number_image, number_image, 0, 255, THRESH_BINARY | THRESH_OTSU);
  resize(number_image, number_image, input_size);
  return number_image;
}