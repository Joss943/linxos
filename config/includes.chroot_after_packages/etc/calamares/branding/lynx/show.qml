/* Lynx OS : diaporama pendant la copie des fichiers */
import QtQuick 2.0;
import calamares.slideshow 1.0;

Presentation
{
    id: presentation

    Timer {
        interval: 15000
        repeat: true
        onTriggered: presentation.goToNextSlide()
    }

    Slide {
        Image {
            id: logo1
            source: "welcome.png"
            width: 420; height: 140
            fillMode: Image.PreserveAspectFit
            anchors.centerIn: parent
        }
        Text {
            anchors.horizontalCenter: logo1.horizontalCenter
            anchors.top: logo1.bottom
            anchors.topMargin: 20
            text: "Lynx OS s'installe. Cela prend quelques minutes.<br/>Tu pourras ensuite choisir ton interface : Expert, Windows 11, macOS ou Lite."
            wrapMode: Text.WordWrap
            width: 600
            horizontalAlignment: Text.Center
        }
    }

    Slide {
        Text {
            anchors.centerIn: parent
            text: "<b>Léger et sécurisé</b><br/><br/>Pare-feu actif, mises à jour de sécurité automatiques,<br/>et un bureau qui laisse la mémoire à tes applications."
            wrapMode: Text.WordWrap
            width: 600
            horizontalAlignment: Text.Center
        }
    }
}
