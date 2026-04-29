clc; clear; close all;

% --- Parameters ---
beta = 0.05;      % MUCH smaller = slower, clearer motion
steps = 100;

% --- True gravity ---
g_true = [0; 0; -1];

% --- Initial estimate (very wrong on purpose) ---
theta = pi/2; % 90 degrees off
R_est = axang2rotm([1 0 0 theta]);

% Store history for trail
trail = [];

figure;
axis equal;
grid on;
xlabel('X'); ylabel('Y'); zlabel('Z');
view(30,25);
axis([-1 1 -1 1 -1 1]);
hold on;

for k = 1:steps
    
    % Estimated gravity
    g_est = R_est' * g_true;
    
    % Error (this drives the gradient idea)
    error = cross(g_est, g_true);
    
    % Normalize error direction
    if norm(error) > 1e-6
        axis_corr = error / norm(error);
    else
        axis_corr = [0;0;0];
    end
    
    angle_corr = beta * norm(error);
    
    % Small rotation step (the "gradient step")
    dR = axang2rotm([axis_corr' angle_corr]);
    
    % Update estimate
    R_est = dR * R_est;
    
    % Save path
    trail = [trail, g_est];
    
    % --- Draw ---
    cla;
    
    % True gravity (green, thick)
    quiver3(0,0,0, g_true(1), g_true(2), g_true(3), ...
        'g','LineWidth',3,'MaxHeadSize',0.5);
    
    % Estimated gravity (red)
    quiver3(0,0,0, g_est(1), g_est(2), g_est(3), ...
        'r','LineWidth',3,'MaxHeadSize',0.5);
    
    % Error direction (blue)
    quiver3(0,0,0, error(1), error(2), error(3), ...
        'b','LineWidth',2,'MaxHeadSize',0.5);
    
    % Trail of movement (black dots)
    plot3(trail(1,:), trail(2,:), trail(3,:), 'k.', 'MarkerSize',10);
    
    legend('True Gravity','Estimated Gravity','Gradient Direction','Path');
    title(sprintf('Step %d (Watch red move toward green)', k));
    
    drawnow;
    pause(0.08); % <-- slows animation way down
end