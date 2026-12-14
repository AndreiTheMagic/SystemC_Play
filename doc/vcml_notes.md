## Setup
  ### Arch Linux:
    sudo pacman -Syu systemc
    Cmake il gaseste dupa
    #### VCML:
    git clone --recursive https://github.com/machineware-gmbh/vcml.git
    cmake -S vcml -B vcml/build -DCMAKE_BUILD_TYPE=Release
    cmake --build vcml/build -j
  
