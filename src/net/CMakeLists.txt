reborn_add_library(net
  DEPENDS core data sim
  SOURCES Bytes.h Datagrams.h Packet.h Packet.cpp Transport.h Transport.cpp ObjectStates.h ObjectStates.cpp
    GameSearch.h GameSearch.cpp Session.h Session.cpp
    PlayersNews.h PlayersNews.cpp
)
