IHM for the robot Krabi

<img width="822" height="540" alt="image" src="https://github.com/user-attachments/assets/f37fbbde-5660-4250-abe4-3935b2da68c0" />

<img width="822" height="540" alt="image" src="https://github.com/user-attachments/assets/64aea056-fdfd-4193-a245-e2be47b85c77" />

<img width="822" height="540" alt="image" src="https://github.com/user-attachments/assets/514d1fa2-3169-4dd5-992f-2d5c7807aa1e" />

<img width="822" height="540" alt="image" src="https://github.com/user-attachments/assets/9dee1577-5ff5-4427-a459-c2fc4067ba48" />

(we can see here that the RoIs are tuned for the real robot, and not for the simulation!)

Compatible with ROS messages from anywhere, so can be tested from simulation, or from a .mcap record: `ros2 bag play path_to_file.mcap`

The banner on every page shows the message of the robot's GoalStrat diagnostic (`goal_strat: GoalStrat`, with its `state` value), coloured by its level and state. The *Prépa* page has a "Pré-match" section: the tirette and the "LANCER LE RECALAGE" button (service `/krabi_ns/start_recalage`). With `--simu`, a click on the tirette calls `/krabi_ns/pull_tirette` (`hold_tirette:=True` in the simulation launch). On the *Diag* page, tap a ROS diagnostic to read its full message and values.

UI in [Slint](https://slint.dev) (`ui/*.slint`), logic and ROS in C++ (`src/`). The images are embedded in the executable.

To build, the Slint C++ SDK is needed (one-off): unpack `Slint-cpp-<version>-Linux-<arch>.tar.gz` and `slint-compiler-Linux-<arch>.tar.gz` from https://github.com/slint-ui/slint/releases in the same folder, then

```
SLINT_PREFIX=/path/to/Slint-cpp-1.19.1-Linux-arm64 colcon build --merge-install --symlink-install --packages-select krabi_gui
ros2 run krabi_gui krabi_gui [--simu] [--publish-tirette]
```

(`--simu`: simulation camera topic, fixed batteries and simulated time (`use_sim_time`, so that the robot pose follows a restart of the simulator); `--publish-tirette`: the GUI chooses the team colour and publishes it.) Tests: `colcon test --packages-select krabi_gui`.

On the real robot, there is a service dedicated: [krabi_gui.service](https://github.com/VictorDubois/krabi-startscripts/blob/main/krabi_gui.service)
