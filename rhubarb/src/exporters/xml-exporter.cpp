#include "xml-exporter.h"

#include <pugixml.hpp>

#include "exporter-tools.h"
#include "tools/platform-tools.h"

void XmlExporter::exportAnimation(const ExporterInput& input, std::ostream& outputStream) {
    pugi::xml_document document;

    // Add metadata
    pugi::xml_node resultElement = document.append_child("rhubarbResult");
    pugi::xml_node metadataElement = resultElement.append_child("metadata");

    pugi::xml_node soundFileElement = metadataElement.append_child("soundFile");
    soundFileElement.text().set(pathToUtf8(absolute(input.inputFilePath)));

    pugi::xml_node durationElement = metadataElement.append_child("duration");
    durationElement.text().set(formatDuration(input.animation.getRange().getDuration()));

    // Add mouth cues
    pugi::xml_node mouthCuesElement = resultElement.append_child("mouthCues");
    for (auto& timedShape : dummyShapeIfEmpty(input.animation, input.targetShapeSet)) {
        pugi::xml_node mouthCueElement = mouthCuesElement.append_child("mouthCue");
        mouthCueElement.append_attribute("start").set_value(formatDuration(timedShape.getStart()));
        mouthCueElement.append_attribute("end").set_value(formatDuration(timedShape.getEnd()));
        mouthCueElement.text().set(ShapeConverter::get().toString(timedShape.getValue()));
    }

    document.save(outputStream, "  ");
}
