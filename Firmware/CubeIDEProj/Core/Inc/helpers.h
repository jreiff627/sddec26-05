//PWM
/*
      //-------Start and Config PWMs
  	  uint32_t p1 = __HAL_TIM_GET_AUTORELOAD(&htim1);
  	  uint32_t p2 = __HAL_TIM_GET_AUTORELOAD(&htim2);
  	  uint32_t p3 = __HAL_TIM_GET_AUTORELOAD(&htim3);
  	  uint32_t p4 = __HAL_TIM_GET_AUTORELOAD(&htim4);

  	  //setting Duty Cycles

  	 __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, (p1+1)/4);
  	 __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, (p2+1)/2);
  	 __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, (p3+1)/2);
  	 __HAL_TIM_SET_COMPARE(&htim4, TIM_CHANNEL_3, (p4+1)/4);

  	__HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 500);  // 25%
  	__HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, 1000);  // 50%
  	__HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, 500);  // 75%
  	__HAL_TIM_SET_COMPARE(&htim4, TIM_CHANNEL_3, 500); // 100%


	  HAL_Delay(100);

	  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
	  HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);
	  HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1);
	  HAL_TIM_PWM_Start(&htim4, TIM_CHANNEL_3);
	 */
