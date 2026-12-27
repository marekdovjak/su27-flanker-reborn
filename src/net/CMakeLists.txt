reborn_add_library(net
  DEPENDS core data sim
  SOURCES Bytes.h Datagrams.h Packet.h Packet.cpp Transport.h Transport.cpp ObjectStates.h ObjectStates.cpp
    ShortText.h NearAddresses.h NearAddresses.cpp GameSearch.h GameSearch.cpp Session.h Session.cpp
    SharingPackets.h SharingPackets.cpp Sharing.h Sharing.cpp
    PlayersNews.h PlayersNews.cpp
)
